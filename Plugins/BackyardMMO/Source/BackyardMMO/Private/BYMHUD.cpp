#include "BYMHUD.h"
#include "BYMBuildInfo.h"
#include "BYMBoard.h"
#include "BYMCameraPawn.h"
#include "BYMGameInstance.h"
#include "BYMPlayerController.h"
#include "BYMSettings.h"
#include "SBYMWorldMap.h"
#include "BYMWorldMapViewRules.h"
#include "SBYMInfernoMap.h"
#include "SBYMYardPlanner.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMUILayoutTestFixture.h"
#endif
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Text/TextLayout.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Math/TransformCalculus2D.h"
#include "Rendering/SlateRenderTransform.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace BYMUI
{
    const FLinearColor Ink(.12f,.075f,.025f,1.f);
    const FLinearColor Muted(.30f,.24f,.14f,1.f);
    const FLinearColor Paper(.86f,.81f,.61f,1.f);
    const FLinearColor White=FLinearColor::White;
    const FLinearColor Gold(1.f,.83f,.27f,1.f);
    const FLinearColor Red(.65f,.035f,.015f,1.f);
    const FLinearColor Green(.12f,.36f,.025f,1.f);
    const FSlateBrush* WhiteBrush(){return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));}
    FSlateFontInfo Font(int32 Size,bool Heading=false)
    {
        const TSharedPtr<IPlugin> Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        if(!Plugin)return FCoreStyle::GetDefaultFontStyle(Heading?TEXT("Bold"):TEXT("Regular"),Size);
        FSlateFontInfo Result(FPaths::Combine(Plugin->GetContentDir(),Heading?TEXT("UI/Fonts/GROBOLD.ttf"):TEXT("UI/Fonts/Verdana.ttf")),Size);
        return Result;
    }
    FSlateFontInfo ButtonFont(int32 Size=13)
    {
        FSlateFontInfo Result=Font(Size,true);
        Result.OutlineSettings.OutlineSize=1;
        Result.OutlineSettings.OutlineColor=FLinearColor::Black;
        return Result;
    }
    TSharedPtr<FJsonObject> Parse(const FString& Text)
    {
        TSharedPtr<FJsonObject> Obj;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Obj);return Obj;
    }
    TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Key)
    {
        const TSharedPtr<FJsonObject>* Value=nullptr;
        return Obj&&Obj->TryGetObjectField(Key,Value)&&Value?*Value:nullptr;
    }
    FString String(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Key,const FString& Default=TEXT(""))
    {
        FString Value;return Obj&&Obj->TryGetStringField(Key,Value)?Value:Default;
    }
    double Number(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Key,double Default=0)
    {
        double Value=0;return Obj&&Obj->TryGetNumberField(Key,Value)?Value:Default;
    }
    bool Bool(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Key,bool Default=false)
    {
        bool Value=false;return Obj&&Obj->TryGetBoolField(Key,Value)?Value:Default;
    }
    TArray<TSharedPtr<FJsonValue>> Array(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Key)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
        return Obj&&Obj->TryGetArrayField(Key,Values)&&Values?*Values:TArray<TSharedPtr<FJsonValue>>();
    }
    FString Json(const TSharedRef<FJsonObject>& Obj)
    {
        FString Text;FJsonSerializer::Serialize(Obj,TJsonWriterFactory<>::Create(&Text));return Text;
    }
    bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B);
    bool EqualQuoteObjects(const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
    {
        if(!A||!B)return !A&&!B;
        if(A->Values.Num()!=B->Values.Num())return false;
        for(const auto& Pair:A->Values)
        {
            const auto* Other=B->Values.Find(Pair.Key);
            if(!Other||!EqualQuoteValues(Pair.Value,*Other))return false;
        }
        return true;
    }
    bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B)
    {
        if(!A||!B)return !A&&!B;
        if(A->Type!=B->Type)return false;
        switch(A->Type)
        {
        case EJson::None:case EJson::Null:return true;
        case EJson::String:return A->AsString()==B->AsString();
        case EJson::Number:return A->AsNumber()==B->AsNumber();
        case EJson::Boolean:return A->AsBool()==B->AsBool();
        case EJson::Object:return EqualQuoteObjects(A->AsObject(),B->AsObject());
        case EJson::Array:
            {
                const auto& Left=A->AsArray();const auto& Right=B->AsArray();
                if(Left.Num()!=Right.Num())return false;
                for(int32 I=0;I<Left.Num();++I)if(!EqualQuoteValues(Left[I],Right[I]))return false;
                return true;
            }
        default:return false;
        }
    }
    FString Count(double Value){return FText::AsNumber(static_cast<int64>(Value)).ToString();}
    FString Decimal(double Value)
    {return FText::AsNumber(Value).ToString();}
    FString PlainText(FString Value)
    {
        Value.ReplaceInline(TEXT("<br>"),TEXT("\n"),ESearchCase::IgnoreCase);
        Value.ReplaceInline(TEXT("<br/>"),TEXT("\n"),ESearchCase::IgnoreCase);
        Value.ReplaceInline(TEXT("<br />"),TEXT("\n"),ESearchCase::IgnoreCase);
        FString Result;bool InTag=false;
        for(const TCHAR C:Value){if(C==TEXT('<'))InTag=true;else if(C==TEXT('>'))InTag=false;else if(!InTag)Result.AppendChar(C);}
        Result.ReplaceInline(TEXT("&amp;"),TEXT("&"));Result.ReplaceInline(TEXT("&nbsp;"),TEXT(" "));
        Result.ReplaceInline(TEXT("&quot;"),TEXT("\""));Result.ReplaceInline(TEXT("&#39;"),TEXT("'"));
        return Result;
    }
    FString Duration(double Seconds)
    {
        const int64 S=FMath::Max<int64>(0,FMath::CeilToInt64(Seconds));
        if(S>=86400)return FString::Printf(TEXT("%lldd %lldh"),S/86400,(S/3600)%24);
        if(S>=3600)return FString::Printf(TEXT("%lldh %lldm"),S/3600,(S/60)%60);
        if(S>=60)return FString::Printf(TEXT("%lldm %llds"),S/60,S%60);
        return FString::Printf(TEXT("%llds"),S);
    }
    FString Cost(const TSharedPtr<FJsonObject>& Obj)
    {
        TArray<FString> Parts;
        const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        const TCHAR* Names[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo")};
        for(int32 I=0;I<4;++I)if(Number(Obj,Keys[I])>0)Parts.Add(Count(Number(Obj,Keys[I]))+TEXT(" ")+Names[I]);
        return Parts.Num()?FString::Join(Parts,TEXT("  /  ")):TEXT("No resource cost");
    }
}

struct FBYMUIArt
{
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
    double RetryAfter = 0.;
    FBYMUIArt(UTexture2D* InTexture,const FVector2D& SourceSize):Texture(InTexture)
    {
        Brush=*BYMUI::WhiteBrush();
        if(InTexture)Brush.SetResourceObject(InTexture);
        Brush.DrawAs=ESlateBrushDrawType::Image;
        // Texture compilation may expose a temporary 4x4 resource. Source
        // dimensions are stable before import, during compilation and after it.
        Brush.ImageSize=SourceSize;
    }
};

/** Source artwork and layouts rendered by native Slate. Only the host changes game state. */
class SBYMRoot : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SBYMRoot){} SLATE_ARGUMENT(TWeakObjectPtr<ABYMPlayerController>,Controller) SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        PC=Args._Controller;SetVisibility(EVisibility::SelfHitTestInvisible);PrepareStyles();BuildRoot();
    }
    virtual FReply OnMouseWheel(const FGeometry& Geometry,const FPointerEvent& Event) override
    {
        // A scroll box inside the dialog handles its wheel first. Unhandled wheel
        // events must not zoom the yard behind an open popup.
        if(MissionDockHost.IsValid()&&MissionUIVisible()&&MissionDockHost->GetCachedGeometry().IsUnderLocation(Event.GetScreenSpacePosition()))return FReply::Handled();
        return Popup.IsEmpty()?SCompoundWidget::OnMouseWheel(Geometry,Event):FReply::Handled();
    }
    virtual bool SupportsKeyboardFocus()const override
    {return PlanetScreen.IsValid()&&IsPlanetConfirmation();}
    virtual FReply OnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override
    {
        if(PlanetScreen&&Event.GetKey()==EKeys::Escape)
        {
            if(IsPlanetConfirmation())DismissPlanetOrPopup();
            else if(Popup==TEXT("MapRoom")){ClosePopup();FSlateApplication::Get().SetAllUserFocusToGameViewport();}
            return FReply::Handled();
        }
        if(Popup==TEXT("MapRoom")&&Event.GetKey()==EKeys::Home)
        {FindPlanetHome();return FReply::Handled();}
        return SCompoundWidget::OnKeyDown(Geometry,Event);
    }
    virtual void Tick(const FGeometry& Geometry,double Time,float Delta) override
    {
        SCompoundWidget::Tick(Geometry,Time,Delta);
        if(Popup==TEXT("Chaos")&&ChaosPreviewImage)ChaosPreviewImage->Invalidate(EInvalidateWidgetReason::Paint);
        ViewportWidth=FMath::Max(1.f,static_cast<float>(Geometry.GetLocalSize().X));
        ViewportHeight=FMath::Max(1.f,static_cast<float>(Geometry.GetLocalSize().Y));
        const bool CompactMissions=ViewportHeight<660.f;
        if(CompactMissions!=bCompactMissionDock){bCompactMissionDock=CompactMissions;RefreshMissionDock();}
        if(!PC.IsValid())return;
        PC->bWorldMapOpen=Popup==TEXT("Events")||Popup==TEXT("EventsAttack")||Popup==TEXT("InfernoMap")||Popup==TEXT("InfernoMapAttack")||Popup==TEXT("YardPlanner")||Popup==TEXT("MapRoom")||Popup==TEXT("MapAttack")||Popup==TEXT("MapAbandon")||Popup==TEXT("MapRelocate")||Popup==TEXT("ProtectionConfirm");
        PC->bHostAdminOpen=Popup==TEXT("ServerAdmin")&&AdminAvailable();
        PC->bChampionNameOpen=Popup==TEXT("ChampionRename");
        PollAdminSnapshot();
        PC->bPointerOverGameUI=false;
        if(FSlateApplication::IsInitialized())
        {
            const FVector2D Pointer=FSlateApplication::Get().GetCursorPos();
            for(int32 I=BoardInputBlockers.Num()-1;I>=0;--I)
            {
                const TSharedPtr<SWidget> Panel=BoardInputBlockers[I].Pin();
                if(!Panel){BoardInputBlockers.RemoveAt(I);continue;}
                if(Panel->GetVisibility().IsVisible()&&Panel->GetCachedGeometry().IsUnderLocation(Pointer))
                    PC->bPointerOverGameUI=true;
            }
        }
        const bool bSnapshotChanged=SeenSnapshot!=PC->SnapshotRevision;
        if(bSnapshotChanged)
        {
            const double PreviousPicked=BYMUI::Number(Shop(),TEXT("mushroomsPicked"),-1);
            const double PreviousShiny=BYMUI::Number(Shop(),TEXT("mushroomShinyEarned"),-1);
            // The controller has already enriched this revision. All HUD consumers
            // treat it as immutable, including the objects retained for quotes.
            SeenSnapshot=PC->SnapshotRevision;Snapshot=PC->GetSnapshotObject();
            SampleTime=BYMUI::Number(Snapshot,TEXT("now"),FDateTime::UtcNow().ToUnixTimestamp());SampleClock=FPlatformTime::Seconds();
            const bool InfernoContext=UsingInfernoResources();
            if(bViewedInfernoContext!=InfernoContext){bViewedInfernoContext=InfernoContext;if(bGame)BuildGame();}
            // The dock is collapsed for the whole battle. Evaluate the latest
            // roster once it becomes visible again, not at combat frequency.
            if(!Battle())
            {
                const FString MissionKey=MissionStructureKey();
                if(MissionKey!=SeenMissionStructure)
                {SeenMissionStructure=MissionKey;RefreshMissionDock();if(Popup==TEXT("Missions")||Popup==TEXT("MissionInfo"))bRefreshPopup=true;}
            }
            if((Popup==TEXT("Missions")||Popup==TEXT("MissionInfo")||Popup==TEXT("MissionClaim"))&&!MissionUIVisible())ClosePopup();
            else if((Popup==TEXT("MissionInfo")||Popup==TEXT("MissionClaim"))&&(!Mission(SelectedMission)||BYMUI::Number(Mission(SelectedMission),TEXT("state"))==2))ClosePopup();
            const double Picked=BYMUI::Number(Shop(),TEXT("mushroomsPicked"),-1),Earned=BYMUI::Number(Shop(),TEXT("mushroomShinyEarned"),-1);
            // Report only newly completed authoritative picks. Initial/rejoined
            // snapshots never replay old rewards, and newer actions/errors win.
            if(PreviousPicked>=0&&PreviousShiny>=0&&Picked>PreviousPicked&&Earned>=PreviousShiny
                &&!MushroomCommandMessage.IsEmpty()&&PC->StatusMessage==MushroomCommandMessage
                &&PC->LastCommandOperation==TEXT("clearmushroom")&&PC->bLastCommandSucceeded
                &&!PC->IsCommandPending()&&PC->PlacementMode.IsEmpty())
            {
                FString Message=Picked-PreviousPicked==1?TEXT("Mushroom cleared."):BYMUI::Count(Picked-PreviousPicked)+TEXT(" mushrooms cleared.");
                Message+=Earned>PreviousShiny?TEXT(" Found ")+BYMUI::Count(Earned-PreviousShiny)+TEXT(" Shiny."):TEXT(" No Shiny found this time.");
                PC->StatusMessage=Message;MushroomCommandMessage=Message;
            }
        }
        if(SeenLadder!=PC->LadderRevision)
        {
            SeenLadder=PC->LadderRevision;ReceiveRivalsPage(PC->LastLadder);
        }
        if(SeenWorldMap!=PC->WorldMapRevision)
        {
            SeenWorldMap=PC->WorldMapRevision;
            const auto Response=PC->WorldMapResponse;
            WorldMap=BYMUI::Object(Response,TEXT("map"));
            if(!WorldMap&&Response)
            {
                WorldMap=MakeShared<FJsonObject>();WorldMap->SetBoolField(TEXT("available"),false);
                WorldMap->SetStringField(TEXT("reason"),BYMUI::String(Response,TEXT("error")));
            }
            if(BYMUI::Bool(WorldMap,TEXT("available"))&&!bMapCentered)
            {
                MapCenterX=static_cast<int32>(BYMUI::Number(WorldMap,TEXT("centerX"),BYMUI::Number(WorldMap,TEXT("homeX"),250)));
                MapCenterY=static_cast<int32>(BYMUI::Number(WorldMap,TEXT("centerY"),BYMUI::Number(WorldMap,TEXT("homeY"),250)));
                bMapCentered=true;
                if(SelectedMapCellId.IsEmpty())SelectedMapCellId=BYMUI::String(WorldMap,TEXT("homeCellId"));
                SyncPlanetJumpFields();
                if(MapCanvas)MapCanvas->CenterOn(MapCenterX,MapCenterY);
            }
            // A late reply from the previous page must not overwrite a newer
            // navigation request; only shrink the request if ownership pages fell.
            MapOwnedPage=FMath::Clamp(MapOwnedPage,0,FMath::Max(0,static_cast<int32>(BYMUI::Number(WorldMap,TEXT("ownedPages"),1))-1));
            FString Structure=(BYMUI::Bool(WorldMap,TEXT("available"))?TEXT("ready"):TEXT("locked"))+FString::FromInt(MapOwnedPage);
            for(const TCHAR* Key:{TEXT("ownedCells"),TEXT("bookmarks")})
                for(const auto& Value:BYMUI::Array(WorldMap,Key))if(Value&&Value->Type==EJson::Object)Structure+=TEXT("|")+BYMUI::String(Value->AsObject(),TEXT("id"));
            if(Structure!=SeenMapStructure){SeenMapStructure=Structure;RefreshMapPlaces();}
            if(MapCanvas)MapCanvas->Invalidate(EInvalidateWidgetReason::Paint);
        }
        if(SeenInfernoMap!=PC->InfernoMapRevision)
        {
            SeenInfernoMap=PC->InfernoMapRevision;const auto Response=BYMUI::Parse(PC->LastInfernoMap);
            InfernoMapData=BYMUI::Object(Response,TEXT("infernoMap"));
            if(!InfernoMapEntry(SelectedInfernoTarget))SelectedInfernoTarget=BYMUI::String(InfernoMapData,TEXT("ownYardId"));
            if(Popup==TEXT("InfernoMap")||Popup==TEXT("InfernoMapAttack"))bRefreshPopup=true;
        }
        if((Popup==TEXT("InfernoMap")||Popup==TEXT("InfernoMapAttack"))&&Idle()&&FPlatformTime::Seconds()>=NextInfernoMapRefresh)
        {NextInfernoMapRefresh=FPlatformTime::Seconds()+15.;RequestInfernoMap();}
        if(Popup==TEXT("MapRoom")&&FPlatformTime::Seconds()>=NextMapRefresh)
        {NextMapRefresh=FPlatformTime::Seconds()+2.;RequestMap();}
        ReceiveTribeTarget();
        if(bGame!=PC->bAuthenticated){if(!PC->bAuthenticated){ClosePopup();PlannerCanvas.Reset();}BuildRoot();}
        if(!bGame)return;
        // Keep the command entry and feed alive while gameplay snapshots change.
        // A late game-command reply or battle result must not replace this console.
        if(Popup==TEXT("ServerAdmin"))
        {
            SeenCommand=PC->CommandRevision;SelectedBuilding=PC->SelectedBuilding;
            if(bSnapshotChanged)RefreshDeployment();
            bWasAttacking=IsAttacking();
            if(bRefreshPopup){bRefreshPopup=false;RefreshPopup();}
            return;
        }
        if(!PC->PendingProtectionOperation.IsEmpty()&&Popup!=TEXT("ProtectionConfirm"))ShowPopup(TEXT("ProtectionConfirm"));
        if(Popup==TEXT("ProtectionConfirm")&&PC->PendingProtectionOperation.IsEmpty())ClosePopup();
        if(Popup==TEXT("StoreConfirm")&&(!ViewingOwnYard()||Battle()))ClosePopup();
        if((Popup==TEXT("MonsterLab")||Popup==TEXT("LabConfirm"))&&(!ViewingHome()||Battle()))ClosePopup();
        if((Popup==TEXT("Chaos")||Popup==TEXT("ChaosConfirm"))&&!ChaosAtOwnYard())ClosePopup();
        if((Popup==TEXT("Events")||Popup==TEXT("EventsAttack"))&&Battle())ClosePopup();
        if(Popup==TEXT("Catapult")&&(!IsAttacking()||PC->IsCatapultTargeting()))ClosePopup();
        if(Popup.StartsWith(TEXT("Inferno"))&&Battle())ClosePopup();
        const bool Attacking=IsAttacking();
        if(bSnapshotChanged&&Attacking&&bWasAttacking)RefreshDeployment();
        if(Attacking!=bWasAttacking)
        {
            bWasAttacking=Attacking;
            if(Attacking){ClosePopup();PC->PlacementMode.Empty();}
            else if(BYMUI::Object(Snapshot,TEXT("lastBattle")))Popup=TEXT("BattleResult");
            bRefreshPopup=true;RefreshDeployment();
        }
        if(SeenCommand!=PC->CommandRevision)
        {
            SeenCommand=PC->CommandRevision;
            MushroomCommandMessage=PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("clearmushroom")?PC->StatusMessage:FString();
            if(PC->LastCommandOperation==TEXT("plannerMove")&&PlannerCanvas)PlannerCanvas->SetCommandResult(PC->StatusMessage);
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("bunkerTransfer"))BunkerSelection.Reset();
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("shopBuy")&&Popup==TEXT("StoreConfirm"))ShowPopup(TEXT("Store"));
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation.StartsWith(TEXT("champion"))
                &&(Popup==TEXT("ChampionConfirm")||Popup==TEXT("ChampionRename")))
            {const FString Op=PC->LastCommandOperation;bNameNewChampionWhenReady=Op==TEXT("championRaise");SelectedChampion.Empty();ShowChampions(Op==TEXT("championRaise")?0:Op==TEXT("championFreeze")||Op==TEXT("championRelease")?2:Op==TEXT("championThaw")?0:ChampionReturnPage);}
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation.StartsWith(TEXT("lab"))&&Popup==TEXT("LabConfirm"))ShowLab();
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation.StartsWith(TEXT("chaos"))&&Popup==TEXT("ChaosConfirm"))ShowChaos(ChaosResearchTab);
            ReceiveInfernoCommandResult(PC->LastCommandOperation,PC->bLastCommandSucceeded);
            ReceiveCarnageCommandResult(PC->LastCommandOperation,PC->bLastCommandSucceeded);
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("bunkerDismiss")&&Popup==TEXT("DismissBunker"))
            {Popup=TEXT("Bunker");bRefreshPopup=true;}
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("juice")&&Popup==TEXT("ConfirmJuice"))
            {Popup=TEXT("Juicer");bRefreshPopup=true;}
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("bunkerJuice")&&Popup==TEXT("ConfirmJuice"))
            {Popup=TEXT("Bunker");bRefreshPopup=true;}
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("missionClaim")&&(Popup==TEXT("MissionInfo")||Popup==TEXT("MissionClaim")))ClosePopup();
            if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("hccFinish")&&Popup==TEXT("FinishHCC"))
            {Popup=TEXT("HatcheryControl");bRefreshPopup=true;}
            if(PC->bLastCommandSucceeded&&(PC->LastCommandOperation==TEXT("mapInspect")||PC->LastCommandOperation==TEXT("mapInvade")))ClosePopup();
            else if(PC->LastCommandOperation==TEXT("mapFindTribe"))
            {
                if(!PC->bLastCommandSucceeded)PendingTribeMission.Empty();
            }
            else if(PC->LastCommandOperation.StartsWith(TEXT("map")))
            {
                if(PlanetScreen)
                {
                    PlanetNotice=PC->StatusMessage;PlanetNoticeUntil=FPlatformTime::Seconds()+5.;
                    if(Popup==TEXT("MapRoom")&&MapCanvas&&FSlateApplication::IsInitialized())
                        FSlateApplication::Get().SetKeyboardFocus(MapCanvas,EFocusCause::SetDirectly);
                }
                if(PC->bLastCommandSucceeded&&PC->LastCommandOperation==TEXT("mapRelocate"))
                {
                    bMapCentered=false;MapCenterX=MapCenterY=-1;SelectedMapCellId.Empty();MapOwnedPage=0;
                    WorldMap.Reset();SeenMapStructure.Empty();RefreshMapPlaces();
                }
                if(PC->bLastCommandSucceeded&&(Popup==TEXT("MapAttack")||Popup==TEXT("MapAbandon")||Popup==TEXT("MapRelocate")))ShowPopup(TEXT("MapRoom"));
                RequestMap();
            }
            // The snapshot is the authority for entering deployment mode. A clicked
            // invade button or a successful acknowledgement alone is insufficient.
            // Battle completion is presented from lastBattle in the same snapshot,
            // including an accepted retreat; do not dismiss that result on its ack.
        }
        if(SelectedBuilding!=PC->SelectedBuilding)
        {
            SelectedBuilding=PC->SelectedBuilding;
            if(!SelectedBuilding.IsEmpty()&&PC->PlacementMode.IsEmpty()&&!Attacking)
            {
                if(Mushroom(SelectedBuilding)){Popup=TEXT("Mushroom");bRefreshPopup=true;}
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==127)ShowPopup(TEXT("Inferno"));
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==22
                    &&BYMUI::Number(Building(SelectedBuilding),TEXT("level"))>0)ShowBunker(SelectedBuilding);
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==16&&HasHCC())ShowArmy(0);
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==9&&HasJuicer())ShowPopup(TEXT("Juicer"));
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==116
                    &&BYMUI::Number(Building(SelectedBuilding),TEXT("level"))>0)ShowLab();
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("level"))>0
                    &&(BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==133||BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==134))
                    ShowChaos(BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==134);
                else if(ViewingHome()&&BYMUI::Number(Building(SelectedBuilding),TEXT("level"))>0
                    &&(BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==114||BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==119))
                    ShowChampions(BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==119?2:0);
                else if(BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==10&&PlannerAvailable())ShowPlanner();
                else {Popup=TEXT("Building");bRefreshPopup=true;}
            }
        }
        if(Popup==TEXT("Mushroom")&&!Mushroom(SelectedBuilding))
        {SelectedBuilding.Empty();PC->SelectedBuilding.Empty();Popup.Empty();bRefreshPopup=true;}
        // Cancelling an unfinished structure removes it from the host snapshot.
        // Never leave controls bound to an identity that no longer exists.
        if((Popup==TEXT("Building")||Popup==TEXT("CancelBuilding")||Popup==TEXT("RecycleTrap")||Popup==TEXT("RecycleBuilding"))&&!SelectedBuilding.IsEmpty()&&!Building(SelectedBuilding))
        {SelectedBuilding.Empty();PC->SelectedBuilding.Empty();ClosePopup();}
        if((Popup==TEXT("Bunker")||Popup==TEXT("DismissBunker"))&&(!ViewingHome()||!Bunker(SelectedBunker)))
        {SelectedBunker.Empty();BunkerSelection.Reset();ClosePopup();}
        if((Popup==TEXT("HatcheryControl")||Popup==TEXT("FinishHCC"))&&(!ViewingHome()||!HasHCC()))ClosePopup();
        if((Popup==TEXT("Juicer")||Popup==TEXT("ConfirmJuice"))&&(!ViewingHome()||!HasJuicer()))ClosePopup();
        if(Popup==TEXT("YardPlanner")&&!PlannerAvailable())ClosePopup();
        if((Popup==TEXT("Champions")||Popup==TEXT("ChampionConfirm")||Popup==TEXT("ChampionRename"))&&(!ViewingHome()||Battle()))ClosePopup();
        if(bPlannerStoreReturn&&!PlannerAvailable()){bPlannerStoreReturn=false;if(Popup==TEXT("Store"))bRefreshPopup=true;}
        // Completing the HCC replaces individual waiting queues. Keep an open
        // Hatchery screen attached to the authoritative central queue immediately.
        if(Popup==TEXT("Army")&&ArmyTab==0&&HasHCC()){Popup=TEXT("HatcheryControl");bRefreshPopup=true;}
        if(bNameNewChampionWhenReady&&Popup==TEXT("Champions")&&Idle()&&ViewingHome()&&!Battle())
        {
            const FString NewId=BYMUI::String(BYMUI::Object(Champions(),TEXT("active")),TEXT("id"));
            if(!NewId.IsEmpty()&&ChampionActionAvailable(TEXT("rename"),NewId))
            {bNameNewChampionWhenReady=false;SelectedChampion=NewId;PrepareChampionAction(TEXT("rename"),NewId);}
        }
        // Open dialogs can depend on building and roster identity. The normal
        // camera and invasion views have no dialog to update. Edits to the
        // local Bunker selection can change row membership between snapshots.
        if(!Popup.IsEmpty()&&Popup!=TEXT("YardPlanner")&&Popup!=TEXT("ChampionConfirm")&&Popup!=TEXT("ChampionRename")
            && (bSnapshotChanged||bRefreshPopup||Popup==TEXT("Bunker")||StructureSource.Pin()!=Snapshot))
        {
            StructureSource=Snapshot;
            FString Structure=StructuralKey();
            if(Structure!=SeenStructure){SeenStructure=MoveTemp(Structure);bRefreshPopup=true;}
        }
        // Numeric values and enabled states use live attributes. Do not recreate
        // buttons on the two-second snapshot timer while a mouse click is in flight.
        if(bRefreshPopup){bRefreshPopup=false;RefreshPopup();}
    }
private:
    TWeakObjectPtr<ABYMPlayerController> PC;
    TSharedPtr<FJsonObject> Snapshot,Ladder,WorldMap;
    TMap<FString,TSharedPtr<FBYMUIArt>> Art;
    TMap<FString,FVector2D> SourceImageSizes;
    bool bSourceImageSizesLoaded=false;
#if WITH_DEV_AUTOMATION_TESTS
    bool bCaptureLayoutProbes=false;
    TMap<FName,TSharedPtr<SWidget>> LayoutProbes;
    FString LayoutFixtureStatus;
    TSharedPtr<FString> StoreFixtureAction;
    bool bStoreFixtureBusy=false;
    TSharedPtr<FString> MenuFixtureAction;
    bool bMenuFixtureHost=false,bMenuFixtureBusy=false;
    TSharedPtr<FString> AdminFixtureAction;
    FString AdminFixtureResponse=TEXT("{\"ok\":true,\"message\":\"Fixture command completed.\"}");
    bool bAdminFixtureEligible=false;
#endif
    TArray<TWeakPtr<SWidget>> BoardInputBlockers;
    FButtonStyle StoneStyle,CardStyle,CloseStyle,WorkerStyle;
    TSharedPtr<SBox> PopupHost,DeploymentHost,MonsterDetailsHost,MissionDockHost;
    TSharedPtr<SEditableTextBox> UsernameBox,PasswordBox,AddressBox;
    TSharedPtr<SEditableTextBox> MapJumpX,MapJumpY;
    TSharedPtr<SBYMWorldMap> MapCanvas;
    TSharedPtr<SBox> PlanetHost,PlanetModal;
    TSharedPtr<SWidget> PlanetScreen;
    TSharedPtr<SScrollBox> MapPlaces,MapDetails;
    mutable TWeakPtr<FJsonObject> SummarySource;
    mutable TSharedPtr<FJsonObject> CellSummary;
    mutable FString SummaryCellId;
    FString PlanetNotice;
    double PlanetNoticeUntil=0.;
    bool bPlanetDetails=true;
    TSharedPtr<SBYMInfernoMap> InfernoMapCanvas;
    TSharedPtr<FJsonObject> InfernoMapData;
    FString SelectedInfernoTarget,InfernoConfirmedTarget,InfernoConfirmedOwner;
    int32 InfernoConfirmedTemplate=0,InfernoConfirmedGeneration=0,SeenInfernoMap=-1,InfernoMapPage=0,InfernoMapSort=0;
    bool bInfernoMapList=false,bInfernoMapSortReverse=false;
    FVector2D InfernoMapCenter=FVector2D(740,200);
    double NextInfernoMapRefresh=0;
    TSharedPtr<SBYMYardPlanner> PlannerCanvas;
    bool bPlannerStoreReturn=false;
    FString SelectedMapCellId,SeenMapStructure;
    FString MapConfirmedCell,MapConfirmedOwner;
    int64 MapConfirmedRevision=0;
    TSharedPtr<FJsonObject> MapConfirmedCost,MissionClaimQuote;
    FString MapConfirmedTitle;
    int32 MapCenterX=-1,MapCenterY=-1,MapListTab=0,MapOwnedPage=0;
    float MapZoom=1.f;
    bool bMapCentered=false;
    double NextMapRefresh=0;
    FString Popup,SelectedBuilding,SelectedHatchery,SeenStructure,InspectedMonster=TEXT("C1"),SelectedProduct=TEXT("BEW");
    FString SeenDeployment;
    TWeakPtr<FJsonObject> StructureSource;
    mutable TWeakPtr<FJsonObject> WorkerSource;
    mutable TArray<TSharedPtr<FJsonObject>> OrderedWorkers;
    // Keep row text stable across Slate prepasses and paints. Never retain an
    // old world snapshot or cache a clock, enabled state or player selection.
    struct FSnapshotLabel
    {
        TWeakPtr<FJsonObject> Source;
        FText Text;
    };
    FString SpeedupBuilding,SpeedupCode=TEXT("SP1");
    bool bStoreOverdrivePage=false;
    TSharedPtr<FJsonObject> StorePurchaseQuote;
    FString InspectedCatapultItem=TEXT("tw0");
    FString SelectedLabPower=TEXT("C3");
    FString SelectedChampion,ChampionQuoteKey,ChampionQuoteTarget,ChampionRenameDraft;
    int32 ChampionPage=0,ChampionReturnPage=0;
    bool bNameNewChampionWhenReady=false;
    TSharedPtr<FJsonObject> ChampionQuote;
    TSharedPtr<SEditableTextBox> ChampionRenameInput;
    TSharedPtr<FJsonObject> LabQuote;
    TSharedPtr<FJsonObject> ChaosQuote;
    TSharedPtr<SImage> ChaosPreviewImage;
    bool ChaosResearchTab=false;
    bool bViewedInfernoContext=false;
    int32 SelectedInfernoStage=0;
    FString SelectedChaosWeapon=TEXT("decoy");
    FString MushroomCommandMessage;
    FString MenuExitError;
    TSharedPtr<FJsonObject> AdminSnapshot;
    TSharedPtr<SScrollBox> AdminFeed;
    TSharedPtr<SEditableTextBox> AdminInput;
    FString AdminError,AdminCommandResult,AdminDraft;
    TArray<FString> AdminHistory;
    int32 AdminHistoryIndex=0,AdminFilter=0;
    int64 AdminClearSequence=0,AdminRenderedSequence=-1;
    double NextAdminPoll=0;
    bool bAdminFeedPaused=false,bAdminAutoScroll=true,bAdminCommandFailed=false;
    FString SelectedMission,ConfirmedMissionToken,SeenMissionStructure;
    FString PendingTribeMission;
    int32 SeenTribeTarget=0;
    int32 MissionWindowState=1;
    int32 SelectedCarnageStage=1;
    TSharedPtr<FJsonObject> CarnageAttackQuote;
    bool bCompactMissionDock=false;
    FString CancelBuildingId,CancelBuildingJob,CancelBuildingKind;
    FString RecycleTrapId;
    TSharedPtr<FJsonObject> RecycleTrapQuote;
    FString RecycleBuildingId;
    TSharedPtr<FJsonObject> RecycleBuildingQuote;
    FString SelectedBunker,DismissBunkerId,DismissBunkerType;
    FString ConfirmedHCCBuilding,ConfirmedHCCToken,JuiceType,JuiceBuilding,JuiceBunker;
    int64 ConfirmedHCCCost=0,JuiceGooPerMonster=0;
    int32 JuiceCount=0,JuiceExpectedReady=0,JuiceExpectedLevel=0;
    TMap<FString,int32> BunkerSelection;
    int32 DismissBunkerExpectedStored=0;
    int32 BuildGroup=1,BuildPage=0,Blueprint=0,LadderPage=0,DecorationCategory=0;
    bool bBeginnerRivals=false;
    FString RivalsError;
    int32 ArmyTab=0,LockerPage=1,StoreCategory=0;
    int32 SeenSnapshot=-1,SeenLadder=-1,SeenCommand=-1,SeenWorldMap=-1;
    bool bGame=false,bCreateAccount=false,bWasAttacking=false,bRefreshPopup=false;
    double SampleTime=0,SampleClock=0;
    float ViewportWidth=1280.f,ViewportHeight=720.f;
    double ServerNow()const{return SampleTime+FMath::Max(0.0,FPlatformTime::Seconds()-SampleClock);}
    TSharedPtr<FJsonObject> Yard()const{return BYMUI::Object(Snapshot,TEXT("yard"));}
    TSharedPtr<FJsonObject> ViewedMapCell()const{return BYMUI::Object(Yard(),TEXT("mapCell"));}
    bool ViewingOwnedMapSite()const{return BYMUI::Bool(ViewedMapCell(),TEXT("owned"))&&BYMUI::Number(ViewedMapCell(),TEXT("kind"))!=101;}
    TSharedPtr<FJsonObject> Home()const
    {const auto H=BYMUI::Object(Snapshot,TEXT("home"));return H?H:Yard();}
    TSharedPtr<FJsonObject> Shop()const{return BYMUI::Object(Home(),TEXT("shop"));}
    // The source active mission menu keeps every ready reward before at most
    // ten pending entries, plus one separately pinned pending priority mission.
    TSharedPtr<FJsonObject> Missions()const{return BYMUI::Object(Home(),TEXT("missions"));}
    TSharedPtr<FJsonObject> Mission(const FString& Id)const
    {
        const auto State=Missions();
        const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
        if(!State||!State->TryGetArrayField(TEXT("entries"),Entries)||!Entries)return nullptr;
        for(const auto& Value:*Entries)
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("id"))==Id)return Value->AsObject();
        return nullptr;
    }
    TArray<TSharedPtr<FJsonObject>> MissionEntries()const
    {
        TArray<TSharedPtr<FJsonObject>> Entries;
        for(const auto& Value:BYMUI::Array(Missions(),TEXT("entries")))
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Entry=Value->AsObject();
            if(BYMUI::Bool(Entry,TEXT("visible"))&&BYMUI::Number(Entry,TEXT("state"))<2)Entries.Add(Entry);
        }
        Entries.Sort([](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
        {
            const bool ReadyA=BYMUI::Number(A,TEXT("state"))==1,ReadyB=BYMUI::Number(B,TEXT("state"))==1;
            if(ReadyA!=ReadyB)return ReadyA;
            const double OrderA=BYMUI::Number(A,TEXT("order")),OrderB=BYMUI::Number(B,TEXT("order"));
            return OrderA!=OrderB?OrderA<OrderB:BYMUI::String(A,TEXT("id"))<BYMUI::String(B,TEXT("id"));
        });
        return Entries;
    }
    FString PriorityMissionId()const
    {
        for(const auto& Entry:MissionEntries())
            if(BYMUI::Number(Entry,TEXT("state"))==0&&BYMUI::Number(Entry,TEXT("priority"))==1)return BYMUI::String(Entry,TEXT("id"));
        return FString();
    }
    TArray<TSharedPtr<FJsonObject>> MissionMenuEntries()const
    {
        TArray<TSharedPtr<FJsonObject>> Entries;int32 Pending=0;const FString PriorityId=PriorityMissionId();
        for(const auto& Entry:MissionEntries())
        {
            if(BYMUI::String(Entry,TEXT("id"))==PriorityId)continue;
            if(BYMUI::Number(Entry,TEXT("state"))!=1&&Pending++>=10)continue;
            Entries.Add(Entry);
        }
        return Entries;
    }
    bool MissionUIVisible()const
    {
        const bool OwnInferno=BYMUI::Bool(Yard(),TEXT("inferno"))
            &&BYMUI::String(Yard(),TEXT("ownerId"))==BYMUI::String(Snapshot,TEXT("selfId"))
            &&BYMUI::String(Yard(),TEXT("id"))==BYMUI::String(Snapshot,TEXT("ownYardId"));
        return (ViewingHome()||OwnInferno)&&!Battle()&&BYMUI::Bool(Missions(),TEXT("available"))
            &&Popup!=TEXT("MapRoom")&&Popup!=TEXT("MapAttack")&&Popup!=TEXT("MapAbandon")&&Popup!=TEXT("MapRelocate")
            &&Popup!=TEXT("InfernoMap")&&Popup!=TEXT("InfernoMapAttack");
    }
    FString MissionLabel(const TCHAR* Key,const FString& Fallback)const
    {return BYMUI::String(BYMUI::Object(Missions(),TEXT("ui")),Key,Fallback);}
    FString MissionText(const FString& Id,const TCHAR* Key)const
    {
        const auto Entry=Mission(Id);FString Result=BYMUI::PlainText(BYMUI::String(Entry,Key));
        const auto Progress=BYMUI::Object(Entry,TEXT("progress"));
        for(const TCHAR* Stat:{TEXT("mushroomspicked"),TEXT("goldmushroomspicked"),TEXT("monstersblended"),TEXT("singleclickbank")})
            Result.ReplaceInline(*(TEXT("#")+FString(Stat)+TEXT("#")),*BYMUI::Count(BYMUI::Number(Progress,Stat)));
        return Result;
    }
    FString MissionStructureKey()const
    {
        FString Key=BYMUI::String(Missions(),TEXT("yardId"))+TEXT(":")+BYMUI::String(Missions(),TEXT("resourceDomain"));
        for(const auto& Entry:MissionEntries())
        {
            Key+=TEXT("|");Key+=BYMUI::String(Entry,TEXT("id"));
            Key+=TEXT(":");Key.AppendInt(static_cast<int32>(BYMUI::Number(Entry,TEXT("state"))));
            Key+=TEXT(":");Key.AppendInt(static_cast<int32>(BYMUI::Number(Entry,TEXT("priority"))));
        }
        return Key;
    }
    TSharedPtr<FJsonObject> Product(const FString& Code)const
    {
        for(const auto& V:BYMUI::Array(Shop(),TEXT("products")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("code"))==Code)return V->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> SpeedupJob(const FString& Id)const
    {
        for(const auto& V:BYMUI::Array(Shop(),TEXT("speedups")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("building"))==Id)return V->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> SpeedupOption(const FString& Id,const FString& Code)const
    {
        for(const auto& V:BYMUI::Array(SpeedupJob(Id),TEXT("options")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("code"))==Code)return V->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> Decoration(int32 Type)const
    {
        for(const auto& V:BYMUI::Array(Shop(),TEXT("decorations")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> Mushroom(const FString& Id)const
    {
        if(ViewingHome())
            for(const auto& V:BYMUI::Array(Shop(),TEXT("mushrooms")))
                if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
        const auto Economy=BYMUI::Object(Yard(),TEXT("economy"));
        const auto Mushrooms=Yard()&&Yard()->HasField(TEXT("mushrooms"))?BYMUI::Array(Yard(),TEXT("mushrooms")):BYMUI::Array(Economy,TEXT("mushrooms"));
        for(const auto& V:Mushrooms)
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> WorkerAt(int32 Index)const
    {
        const auto Workers=BYMUI::Object(Home(),TEXT("workers"));
        if(!Workers)return nullptr;
        if(WorkerSource.Pin()!=Workers)
        {
            WorkerSource=Workers;
            OrderedWorkers.Reset();
            for(const auto& V:BYMUI::Array(Workers,TEXT("entries")))
                if(V.IsValid()&&V->Type==EJson::Object)OrderedWorkers.Add(V->AsObject());
            OrderedWorkers.Sort([](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
            {
                const bool ActiveA=BYMUI::String(A,TEXT("state"))!=TEXT("idle"),ActiveB=BYMUI::String(B,TEXT("state"))!=TEXT("idle");
                return ActiveA!=ActiveB?ActiveA:BYMUI::String(A,TEXT("id"))<BYMUI::String(B,TEXT("id"));
            });
        }
        return OrderedWorkers.IsValidIndex(Index)?OrderedWorkers[Index]:nullptr;
    }
    TSharedPtr<FJsonObject> Hatchery(const FString& Id)const
    {
        for(const auto& Value:BYMUI::Array(Home(),TEXT("hatcheries")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("building"))==Id)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> SelectedHatcheryState()const{return Hatchery(SelectedHatchery);}
    TSharedPtr<FJsonObject> HCC()const{return BYMUI::Object(Home(),TEXT("hcc"));}
    bool HasHCC()const{return !BYMUI::String(HCC(),TEXT("building")).IsEmpty();}
    TSharedPtr<FJsonObject> HCCTrainOption(const FString& Type)const
    {return BYMUI::Object(BYMUI::Object(HCC(),TEXT("trainOptions")),*Type);}
    TSharedPtr<FJsonObject> HCCEntry(const FString& Id)const
    {
        for(const auto& Value:BYMUI::Array(HCC(),TEXT("queue")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("id"))==Id)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> Juicer()const{return BYMUI::Object(Home(),TEXT("juicer"));}
    bool HasJuicer()const{return !BYMUI::String(Juicer(),TEXT("building")).IsEmpty();}
    TSharedPtr<FJsonObject> JuicerOption(const FString& Type)const
    {
        for(const auto& Value:BYMUI::Array(Juicer(),TEXT("options")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("type"))==Type)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> Bunker(const FString& Id)const
    {
        for(const auto& Value:BYMUI::Array(Home(),TEXT("bunkers")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("building"))==Id)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> BunkerOption(const FString& BuildingId,const FString& Type)const
    {
        for(const auto& Value:BYMUI::Array(Bunker(BuildingId),TEXT("options")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("type"))==Type)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> HatcheryTrainOption(const FString& Type)const
    {return BYMUI::Object(BYMUI::Object(SelectedHatcheryState(),TEXT("trainOptions")),*Type);}
    void ResolveHatcherySelection()
    {
        if(SelectedHatcheryState())return;
        SelectedHatchery.Empty();
        for(const auto& Value:BYMUI::Array(Home(),TEXT("hatcheries")))
            if(Value.IsValid()&&Value->Type==EJson::Object)
            {SelectedHatchery=BYMUI::String(Value->AsObject(),TEXT("building"));break;}
    }
    TSharedPtr<FJsonObject> Experience()const{return BYMUI::Object(Yard(),TEXT("experience"));}
    TSharedPtr<FJsonObject> Battle()const{return BYMUI::Object(Snapshot,TEXT("battle"));}
    bool ViewingHome()const{return Yard().IsValid()&&BYMUI::String(Yard(),TEXT("id"))==BYMUI::String(Snapshot,TEXT("selfId"));}
    #include "BYMHUDInferno.inl"
    #include "BYMHUDInfernoMap.inl"
    #include "BYMHUDCreatureCarnage.inl"
    bool UsingInfernoResources()const
    {const FString Army=BYMUI::String(Snapshot,TEXT("armyYardId"));return ViewingOwnInferno()||(!Army.IsEmpty()&&Army==BYMUI::String(Inferno(),TEXT("yardId")));}
    bool IsAttacking()const{return Battle().IsValid()&&(BYMUI::String(Battle(),TEXT("attacker"))==BYMUI::String(Snapshot,TEXT("selfId"))
        ||(BYMUI::Bool(Battle(),TEXT("isAttacker"))&&BYMUI::String(Battle(),TEXT("attackerOwnerId"))==BYMUI::String(Snapshot,TEXT("selfId"))));}
    bool Idle()const
    {
#if WITH_DEV_AUTOMATION_TESTS
        if(StoreFixtureAction)return !bStoreFixtureBusy;
        if(MenuFixtureAction)return !bMenuFixtureBusy;
#endif
        return PC.IsValid()&&!PC->IsCommandPending();
    }
    TSharedPtr<FJsonObject> BuildOption(int32 Type)const{return BYMUI::Object(BYMUI::Object(Snapshot,TEXT("buildOptions")),*FString::FromInt(Type));}
    TSharedPtr<FJsonObject> MonsterOption(const FString& Id)const
    {return BYMUI::Object(BYMUI::Object(Snapshot,TEXT("monsterOptions")),*Id);}
    TSharedPtr<FJsonObject> MonsterStats(const FString& Id,bool Next=false)const
    {return BYMUI::Object(MonsterOption(Id),Next?TEXT("nextStats"):TEXT("currentStats"));}
    FString MonsterArt(const TSharedPtr<FJsonObject>& M,bool Portrait)const
    {
        FString Path=Portrait?BYMUI::String(M,TEXT("portraitTexture")):FString();
        if(Path.IsEmpty())Path=BYMUI::String(M,TEXT("mediumTexture"));
        if(Path.IsEmpty())Path=BYMUI::String(M,TEXT("menuTexture"));
        if(Path.IsEmpty())Path=BYMUI::String(M,TEXT("texture"));
        return Path;
    }
    TSharedPtr<FJsonObject> MonsterDefinition(const FString& Id)const
    {
        for(const auto& V:BYMUI::Array(BYMUI::Object(Snapshot,TEXT("catalog")),TEXT("monsters")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
        return nullptr;
    }
    TArray<TSharedPtr<FJsonObject>> MonsterEntries()const
    {
        TArray<TSharedPtr<FJsonObject>> Result;
        for(const auto& V:BYMUI::Array(BYMUI::Object(Snapshot,TEXT("catalog")),TEXT("monsters")))
        {
            if(!V.IsValid()||V->Type!=EJson::Object)continue;
            const auto M=V->AsObject();
            // The host can unlock an event species without changing its original
            // static source flag. Keep other blocked/split entries hidden; older
            // snapshots retain their existing unlocked Hatchery-only fallback.
            const auto Option=MonsterOption(BYMUI::String(M,TEXT("id")));
            if(BYMUI::Bool(M,TEXT("sourceFake")))continue;
            if(BYMUI::Bool(Option,TEXT("sourceBlocked"),BYMUI::Bool(M,TEXT("sourceBlocked")))&&!(ArmyTab==0&&BYMUI::Bool(Option,TEXT("unlocked"))))continue;
            if(Option)Result.Add(M);
        }
        Result.Sort([](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
        {
            const double PageA=BYMUI::Number(A,TEXT("sourcePage"),1),PageB=BYMUI::Number(B,TEXT("sourcePage"),1);
            if(PageA!=PageB)return PageA<PageB;
            return BYMUI::Number(A,TEXT("sourceOrder"),FCString::Atoi(*BYMUI::String(A,TEXT("id")).Mid(1)))
                <BYMUI::Number(B,TEXT("sourceOrder"),FCString::Atoi(*BYMUI::String(B,TEXT("id")).Mid(1)));
        });
        return Result;
    }
    TSharedPtr<FJsonObject> Definition(int32 Type)const
    {
        for(const auto& V:BYMUI::Array(BYMUI::Object(Snapshot,TEXT("catalog")),TEXT("buildings")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::Number(V->AsObject(),TEXT("id"))==Type)return V->AsObject();
        return nullptr;
    }
    FString MonsterName(const FString& Id)const
    {
        for(const auto& V:BYMUI::Array(BYMUI::Object(Snapshot,TEXT("catalog")),TEXT("monsters")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return BYMUI::String(V->AsObject(),TEXT("name"),Id);
        return Id;
    }
    TSharedPtr<FJsonObject> Building(const FString& Id)const
    {
        for(const auto& V:BYMUI::Array(Yard(),TEXT("buildings")))
            if(V.IsValid()&&V->Type==EJson::Object&&BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
        return nullptr;
    }
    FString StructuralKey()const
    {
        FString Key=BYMUI::String(Yard(),TEXT("id"));
        const auto CurrentYard=Yard();
        const TArray<TSharedPtr<FJsonValue>>* Buildings=nullptr;
        if(CurrentYard&&CurrentYard->TryGetArrayField(TEXT("buildings"),Buildings)&&Buildings)
        {
            Key.Reserve(Key.Len()+Buildings->Num()*24);
            for(const auto& V:*Buildings)
            {
                if(!V||V->Type!=EJson::Object)continue;
                const auto B=V->AsObject();
                Key+=TEXT("|b:");Key+=BYMUI::String(B,TEXT("id"));Key+=TEXT(":");
                Key.AppendInt(static_cast<int32>(BYMUI::Number(B,TEXT("level"))));
            }
        }
        Key+=FString::FromInt(BYMUI::Array(BYMUI::Object(Snapshot,TEXT("catalog")),TEXT("buildings")).Num());
        // Rebuild only when the roster changes. Levels, prices, ready counts and
        // progression timers are live attributes, including the selected detail.
        for(const auto& M:MonsterEntries())Key+=TEXT("|")+BYMUI::String(M,TEXT("id"));
        // Refresh the displayed queue only on identity changes. Countdowns and
        // counts remain live. Other Hatcheries must not rebuild a clicked row,
        // and hatching during an invasion must not recreate the deployment UI.
        if((Popup==TEXT("Army")&&ArmyTab==0)||Popup==TEXT("HatcheryControl"))
            for(const auto& Value:BYMUI::Array(Home(),TEXT("hatcheries")))
            {
                if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
                const auto H=Value->AsObject();const FString BuildingId=BYMUI::String(H,TEXT("building"));
                Key+=TEXT("|h:")+BuildingId+TEXT(":")+BYMUI::Count(BYMUI::Number(H,TEXT("level")));
                if(Popup!=TEXT("HatcheryControl")&&BuildingId!=SelectedHatchery)continue;
                Key+=TEXT(":a:")+BYMUI::String(BYMUI::Object(H,TEXT("active")),TEXT("id"));
                for(const auto& Item:BYMUI::Array(H,TEXT("queue")))
                    if(Item.IsValid()&&Item->Type==EJson::Object)Key+=TEXT(":q:")+BYMUI::String(Item->AsObject(),TEXT("id"));
            }
        if(Popup==TEXT("HatcheryControl"))
        {
            Key+=TEXT("|hcc:")+BYMUI::String(HCC(),TEXT("building"));
            for(const auto& Value:BYMUI::Array(HCC(),TEXT("queue")))
                if(Value.IsValid()&&Value->Type==EJson::Object)Key+=TEXT(":q:")+BYMUI::String(Value->AsObject(),TEXT("id"));
        }
        if(Popup==TEXT("MonsterLab"))
        {
            Key+=TEXT("|lab:")+BYMUI::String(Lab(),TEXT("building"))+TEXT(":")+BYMUI::String(LabJob(),TEXT("id"));
            for(const auto& Value:BYMUI::Array(Lab(),TEXT("powers")))if(Value&&Value->Type==EJson::Object)
                Key+=TEXT(":p:")+BYMUI::String(Value->AsObject(),TEXT("type"))+TEXT(":")+BYMUI::Count(BYMUI::Number(Value->AsObject(),TEXT("level")));
        }
        if(Popup==TEXT("Chaos"))
        {
            Key+=TEXT("|chaos:")+BYMUI::String(ChaosBuilding(),TEXT("building"))+TEXT(":")+BYMUI::String(ChaosJob(),TEXT("id"));
            Key+=TEXT(":stock:")+BYMUI::String(BYMUI::Object(Chaos(),TEXT("stock")),TEXT("id"));
            for(const auto& Value:BYMUI::Array(Chaos(),TEXT("weapons")))if(Value&&Value->Type==EJson::Object)
                Key+=TEXT(":w:")+BYMUI::String(Value->AsObject(),TEXT("type"))+TEXT(":")+BYMUI::Count(BYMUI::Number(Value->AsObject(),TEXT("level")));
        }
        if(Popup==TEXT("Inferno"))Key+=TEXT("|inferno:")+BYMUI::Count(BYMUI::Number(Inferno(),TEXT("portalLevel")))+TEXT(":")+BYMUI::Count(BYMUI::Number(Inferno(),TEXT("descentCompleted")));
        if(Popup==TEXT("Juicer"))
        {
            Key+=TEXT("|juicer:")+BYMUI::String(Juicer(),TEXT("building"));
            for(const auto& Value:BYMUI::Array(Juicer(),TEXT("options")))
                if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::Number(Value->AsObject(),TEXT("ready"))>0)
                    Key+=TEXT(":r:")+BYMUI::String(Value->AsObject(),TEXT("type"));
        }
        // Rebuild the two Bunker lists only when a species enters/leaves a
        // list. Counts, selected quantities and fees are live attributes.
        if(Popup==TEXT("Bunker"))
        {
            Key+=TEXT("|bunker:")+SelectedBunker;
            for(const auto& Value:BYMUI::Array(Bunker(SelectedBunker),TEXT("options")))
                if(Value.IsValid()&&Value->Type==EJson::Object)
                {
                    const auto Option=Value->AsObject();const FString Type=BYMUI::String(Option,TEXT("type"));
                    if(BYMUI::Number(Option,TEXT("ready"))>0||BunkerSelectedCount(Type)>0)Key+=TEXT(":ready:")+Type;
                    if(BYMUI::Number(Option,TEXT("stored"))>0)Key+=TEXT(":stored:")+Type;
                }
        }
        if(Popup==TEXT("Store"))
        {
            for(const auto& V:BYMUI::Array(Shop(),TEXT("products")))if(V.IsValid()&&V->Type==EJson::Object)
            {
                const auto P=V->AsObject();
                if(!BYMUI::String(P,TEXT("kind")).IsEmpty()){Key+=TEXT("|shop:")+BYMUI::String(P,TEXT("code"));continue;}
                Key+=TEXT("|shop:")+BYMUI::String(P,TEXT("code"))+TEXT(":" )
                    +BYMUI::Count(BYMUI::Number(P,TEXT("owned")))+TEXT(":" )+BYMUI::Count(BYMUI::Number(P,TEXT("price")));
            }
            for(const auto& V:BYMUI::Array(Shop(),TEXT("speedups")))if(V.IsValid()&&V->Type==EJson::Object)
            {
                const auto J=V->AsObject();Key+=TEXT("|speed:")+BYMUI::String(J,TEXT("building"))+TEXT(":")
                    +BYMUI::String(J,TEXT("job"))+TEXT(":")+BYMUI::Count(BYMUI::Number(J,TEXT("revision")));
            }
        }
        const auto ActiveChampion=BYMUI::Object(Champions(),TEXT("active"));
        Key+=TEXT("|champion:")+BYMUI::String(ActiveChampion,TEXT("id"))+TEXT(":")+BYMUI::Count(BYMUI::Number(ActiveChampion,TEXT("level")));
        for(const auto& Value:BYMUI::Array(Champions(),TEXT("frozen")))if(Value&&Value->Type==EJson::Object)
            Key+=TEXT("|frozen:")+BYMUI::String(Value->AsObject(),TEXT("id"));
        return Key;
    }
    FVector2D SourceImageSize(const FString& Relative)
    {
        if(!bSourceImageSizesLoaded)
        {
            bSourceImageSizesLoaded=true;
            const TSharedPtr<IPlugin> Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
            FString ManifestText;
            if(Plugin&&FFileHelper::LoadFileToString(ManifestText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/asset-manifest.json"))))
            {
                const auto Manifest=BYMUI::Parse(ManifestText);
                for(const auto& Value:BYMUI::Array(Manifest,TEXT("assets")))
                {
                    if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
                    const auto Asset=Value->AsObject();const FString Source=BYMUI::String(Asset,TEXT("source"));
                    const double Width=BYMUI::Number(Asset,TEXT("width")),Height=BYMUI::Number(Asset,TEXT("height"));
                    if(!Source.IsEmpty()&&FMath::IsFinite(Width)&&FMath::IsFinite(Height)&&Width>0&&Height>0&&Width<=65536&&Height<=65536)
                        SourceImageSizes.Add(Source,FVector2D(Width,Height));
                }
            }
        }
        const FVector2D* Found=SourceImageSizes.Find(Relative);
        return Found?*Found:FVector2D(1,1);
    }
    const FSlateBrush* ImageBrush(const FString& Relative)
    {
        TSharedPtr<FBYMUIArt>& Entry=Art.FindOrAdd(Relative);
        if(!Entry)Entry=MakeShared<FBYMUIArt>(nullptr,SourceImageSize(Relative));
        // A missing or still-importing image must not trigger synchronous
        // package lookups on every paint. Keep a retry path for editor imports.
        if(!Entry->Texture.IsValid()&&!Relative.IsEmpty()&&FPlatformTime::Seconds()>=Entry->RetryAfter)
        {
            if(UTexture2D* Texture=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(Relative)))
            {Entry->Texture.Reset(Texture);Entry->Brush.SetResourceObject(Texture);}
            else Entry->RetryAfter=FPlatformTime::Seconds()+10.;
        }
        // Never replace this allocation: Slate widgets retain its brush address.
        return &Entry->Brush;
    }
    void RecordLayoutProbe(const FName& Name,const TSharedRef<SWidget>& Widget)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if(bCaptureLayoutProbes)LayoutProbes.Add(Name,Widget);
#else
        (void)Name;(void)Widget;
#endif
    }
    FSlateBrush BoxBrush(const FString& Relative,FMargin Margin)
    {FSlateBrush Result=*ImageBrush(Relative);Result.DrawAs=ESlateBrushDrawType::Box;Result.Margin=Margin;return Result;}
    void PrepareStyles()
    {
        // StoneButton.as uses these original images and white Grobold text with a
        // black outline. Explicit brushes remove editor-style dark/disabled tint.
        FSlateBrush Normal=BoxBrush(TEXT("ui/stone3.png"),FMargin(10.f/79.f,10.f/36.f,10.f/79.f,10.f/36.f));
        FSlateBrush Hover=Normal;Hover.TintColor=FSlateColor(FLinearColor(1.12f,1.12f,1.06f));
        FSlateBrush Pressed=Normal;Pressed.TintColor=FSlateColor(FLinearColor(.78f,.78f,.74f));
        StoneStyle.SetNormal(Normal).SetHovered(Hover).SetPressed(Pressed).SetDisabled(Normal)
            .SetNormalPadding(FMargin(10,7)).SetPressedPadding(FMargin(10,8,10,6))
            .SetNormalForeground(FSlateColor(FLinearColor::White)).SetHoveredForeground(FSlateColor(FLinearColor::White))
            .SetPressedForeground(FSlateColor(FLinearColor::White)).SetDisabledForeground(FSlateColor(FLinearColor(.62f,.62f,.58f)));
        FSlateBrush Card=BoxBrush(TEXT("source_client/shapes/1.png"),FMargin(.04f));
        FSlateBrush CardHover=Card;CardHover.TintColor=FSlateColor(FLinearColor(1.05f,1.04f,.94f));
        CardStyle.SetNormal(Card).SetHovered(CardHover).SetPressed(Card).SetDisabled(Card)
            .SetNormalPadding(FMargin(5)).SetPressedPadding(FMargin(5));
        const FSlateBrush Close=*ImageBrush(TEXT("alliances/redx.png"));
        CloseStyle.SetNormal(Close).SetHovered(Close).SetPressed(Close).SetDisabled(Close)
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
        FSlateBrush Empty;Empty.DrawAs=ESlateBrushDrawType::NoDrawType;
        WorkerStyle.SetNormal(Empty).SetHovered(Empty).SetPressed(Empty).SetDisabled(Empty)
            .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
    }
    TSharedRef<SWidget> Text(const FString& Value,int32 Size=12,FLinearColor Color=BYMUI::Ink,bool Heading=false,float WrapWidth=0)
    {return SNew(STextBlock).Text(FText::FromString(Value)).Font(BYMUI::Font(Size,Heading)).ColorAndOpacity(Color).AutoWrapText(false).WrapTextAt(FMath::Max(0.f,WrapWidth)).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);}
    TSharedRef<SWidget> LiveText(TFunction<FString()> Value,int32 Size=12,FLinearColor Color=BYMUI::Ink,bool Heading=false,float WrapWidth=0)
    {return SNew(STextBlock).Text_Lambda([Value](){return FText::FromString(Value());}).Font(BYMUI::Font(Size,Heading)).ColorAndOpacity(Color).AutoWrapText(false).WrapTextAt(FMath::Max(0.f,WrapWidth)).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);}
    TSharedRef<SWidget> Image(const FString& Relative,float Width,float Height)
    {
        const FVector2D SourceSize=SourceImageSize(Relative);
        const double Scale=FMath::Min(Width/SourceSize.X,Height/SourceSize.Y);
        TSharedRef<SImage> Picture=SNew(SImage).Image(ImageBrush(Relative));
        if(Relative==TEXT("ui/title.png"))RecordLayoutProbe(TEXT("Logo"),Picture);
        return SNew(SBox).WidthOverride(Width).HeightOverride(Height).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::HitTestInvisible)
            [SNew(SBox).WidthOverride(static_cast<float>(SourceSize.X*Scale)).HeightOverride(static_cast<float>(SourceSize.Y*Scale))[Picture]];
    }
    TSharedRef<SWidget> Button(const FString& Label,TFunction<void()> Action,TFunction<bool()> Enabled=TFunction<bool()>())
    {
        return SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(10,7)).IsFocusable(false)
            .IsEnabled_Lambda([this,Enabled](){return Idle()&&(!Enabled||Enabled());})
            .OnClicked_Lambda([Action](){Action();if(FSlateApplication::IsInitialized())FSlateApplication::Get().SetAllUserFocusToGameViewport();return FReply::Handled();})
            [SNew(STextBlock).Text(FText::FromString(Label)).Font(BYMUI::ButtonFont()).ColorAndOpacity(FLinearColor::White).Justification(ETextJustify::Center)];
    }
    TSharedRef<SWidget> Wood(const TSharedRef<SWidget>& Content,FMargin Padding=FMargin(10))
    {
        // Keep a stable member brush; Slate retains pointers instead of brush copies.
        ImageBrush(TEXT("ui/wood1.png"));
        auto* Found=Art.Find(TEXT("ui/wood1.png"));
        if(Found){(*Found)->Brush.DrawAs=ESlateBrushDrawType::Box;(*Found)->Brush.Margin=FMargin(15.f/276.f,15.f/54.f,15.f/276.f,15.f/54.f);}
        const TSharedRef<SBorder> Panel=SNew(SBorder).BorderImage(ImageBrush(TEXT("ui/wood1.png"))).Padding(Padding)
            .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})[Content];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));
        return Panel;
    }
    TSharedRef<SWidget> Frame(const TSharedRef<SWidget>& Content,float Width,float Height)
    {
        const FString Prefix=TEXT("source_client/images/");
        TSharedRef<SOverlay> Layers=SNew(SOverlay);
        Layers->AddSlot().Padding(12,11,12,17)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/1.png"))).Visibility(EVisibility::HitTestInvisible)];
        const TSharedRef<SBox> BodyBox=SNew(SBox).WidthOverride(Width-38).HeightOverride(Height-32)
            .HAlign(HAlign_Fill).VAlign(VAlign_Fill).Clipping(EWidgetClipping::ClipToBounds)[Content];
        RecordLayoutProbe(TEXT("Body"),BodyBox);
        Layers->AddSlot().HAlign(HAlign_Fill).VAlign(VAlign_Fill).Padding(31,27,31,33)[BodyBox];
        auto Edge=[this,&Layers,&Prefix](const TCHAR* Name,EHorizontalAlignment H,EVerticalAlignment V,float W,float D,FMargin Padding)
        {Layers->AddSlot().HAlign(H).VAlign(V).Padding(Padding)[SNew(SBox).WidthOverride(W).HeightOverride(D).Visibility(EVisibility::HitTestInvisible)[SNew(SImage).Image(ImageBrush(Prefix+Name))]];};
        Edge(TEXT("2681_frame1_filler_top_frame1_filler_top.png"),HAlign_Left,VAlign_Top,Width-153,21,FMargin(54,6,0,0));
        Edge(TEXT("2678_frame1_filler_bottom_frame1_filler_bottom.png"),HAlign_Left,VAlign_Bottom,Width-100,17,FMargin(62,0,0,10));
        Edge(TEXT("2675_frame1_filler_left_frame1_filler_left.png"),HAlign_Left,VAlign_Top,16,Height-219,FMargin(8,183,0,0));
        Edge(TEXT("2677_frame1_filler_right_frame1_filler_right.png"),HAlign_Right,VAlign_Top,20,Height-158,FMargin(0,50,6,0));
        Edge(TEXT("2671_frame1_bottom_left_frame1_bottom_left.png"),HAlign_Left,VAlign_Bottom,93,64,FMargin(4,0,0,2));
        Edge(TEXT("2676_frame1_bottom_right_frame1_bottom_right.png"),HAlign_Right,VAlign_Bottom,112,158,FMargin(0,0,0,5));
        Edge(TEXT("2683_frame1_top_left_frame1_top_left.png"),HAlign_Left,VAlign_Top,54,182,FMargin(0));
        Edge(TEXT("2673_frame1_top_right_frame1_top_right.png"),HAlign_Right,VAlign_Top,123,58,FMargin(0,3,2,0));
        Edge(TEXT("2680_frame1_top_middle_frame1_top_middle.png"),HAlign_Center,VAlign_Top,280,31,FMargin(0));
        Edge(TEXT("2672_frame1_bottom_middle_frame1_bottom_middle.png"),HAlign_Center,VAlign_Bottom,432,27,FMargin(0,0,0,4));
        const TSharedRef<SBox> Panel=SNew(SBox).WidthOverride(Width+24).HeightOverride(Height+28)
            [SNew(SBorder).BorderImage(BYMUI::WhiteBrush()).BorderBackgroundColor(FLinearColor::Transparent).Padding(0)
                .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
                .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
                .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})[Layers]];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));
        RecordLayoutProbe(TEXT("Frame"),Panel);
        return Panel;
    }
    TSharedRef<SVerticalBox> DialogBody(const FString& Title)
    {
        TSharedRef<SVerticalBox> Body=SNew(SVerticalBox);
        const TSharedRef<SWidget> Heading=Text(Title,23,BYMUI::Ink,true);
        RecordLayoutProbe(TEXT("Title"),Heading);
        Body->AddSlot().AutoHeight().Padding(5,8,5,12)
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Heading]
            +SHorizontalBox::Slot().AutoWidth()
                [SNew(SBox).WidthOverride(27).HeightOverride(27)
                    [SNew(SButton).ButtonStyle(&CloseStyle).ContentPadding(0).IsFocusable(false).ToolTipText(FText::FromString(TEXT("Close")))
                        .OnClicked_Lambda([this](){DismissPlanetOrPopup();return FReply::Handled();})[SNew(SBox)]]]];
        return Body;
    }
    void Command(const FString& Operation,const TSharedRef<FJsonObject>& Request)
    {
#if WITH_DEV_AUTOMATION_TESTS
        if(StoreFixtureAction){*StoreFixtureAction=Operation+TEXT(":")+BYMUI::Json(Request);bStoreFixtureBusy=true;return;}
#endif
        if(PC.IsValid())PC->SendCommand(Operation,BYMUI::Json(Request));
    }
    void BuildingCommand(const FString& Operation,const FString& Id)
    {TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();R->SetStringField(TEXT("building"),Id);Command(Operation,R);}
    void MonsterCommand(const FString& Operation,const FString& Id)
    {TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();R->SetStringField(TEXT("type"),Id);Command(Operation,R);}
    TSharedPtr<FJsonObject> PlannerState()const{return BYMUI::Object(Home(),TEXT("planner"));}
    bool PlannerAvailable()const
    {return ViewingHome()&&!Battle()&&BYMUI::Bool(PlannerState(),TEXT("available"));}
    FString PlannerLabel(const TCHAR* Key,const TCHAR* Fallback)const
    {return BYMUI::String(BYMUI::Object(PlannerState(),TEXT("ui")),Key,Fallback);}
    void ShowPlanner()
    {
        if(!PlannerAvailable())return;
        if(PlannerCanvas)PlannerCanvas->CancelSelection();
        ShowPopup(TEXT("YardPlanner"));
    }
    void OpenPlannerExpansion()
    {
        if(!PlannerAvailable())return;
        if(PlannerCanvas)PlannerCanvas->CancelSelection();
        bPlannerStoreReturn=true;StoreCategory=0;SelectedProduct=TEXT("ENL");ShowPopup(TEXT("Store"));
    }
    void ReturnToPlannerFromStore()
    {
        if(bPlannerStoreReturn&&PlannerAvailable())ShowPlanner();
    }
    void SendPlannerMove(const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY)
    {
        if(!PlannerAvailable()||!Idle())return;
        const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),Id);
        Request->SetNumberField(TEXT("x"),X);Request->SetNumberField(TEXT("y"),Y);
        Request->SetNumberField(TEXT("expectedX"),ExpectedX);Request->SetNumberField(TEXT("expectedY"),ExpectedY);
        if(!PC->SendCommand(TEXT("plannerMove"),BYMUI::Json(Request))&&PlannerCanvas)
            PlannerCanvas->SetCommandResult(PC->bAuthenticated?PC->StatusMessage:FString(TEXT("Reconnect to your host before moving buildings.")));
    }
    TSharedRef<SWidget> PlannerDialog()
    {
        using namespace BYMUI;
        TSharedRef<SVerticalBox> Body=DialogBody(PlannerLabel(TEXT("title"),TEXT("YARD PLANNER")));
        const TSharedRef<SBYMYardPlanner> Canvas=SAssignNew(PlannerCanvas,SBYMYardPlanner)
            .YardData_Lambda([this](){return Yard();}).PlannerData_Lambda([this](){return PlannerState();})
            .CanInteract_Lambda([this](){return PlannerAvailable()&&Idle();})
            .BrushResolver([this](const FString& Path){return ImageBrush(Path);}).LabelFont(Font(10))
            .OnMove_Lambda([this](const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY){SendPlannerMove(Id,X,Y,ExpectedX,ExpectedY);});
        TSharedRef<SVerticalBox> Tools=SNew(SVerticalBox);
        const auto ZoomIn=Button(PlannerLabel(TEXT("zoomIn"),TEXT("Zoom In")),[this](){if(PlannerCanvas)PlannerCanvas->ZoomIn();},[this](){return PlannerCanvas&&PlannerCanvas->CanZoomIn();});
        const auto ZoomOut=Button(PlannerLabel(TEXT("zoomOut"),TEXT("Zoom Out")),[this](){if(PlannerCanvas)PlannerCanvas->ZoomOut();},[this](){return PlannerCanvas&&PlannerCanvas->CanZoomOut();});
        Tools->AddSlot().AutoHeight().Padding(0,0,0,5)[ZoomIn];Tools->AddSlot().AutoHeight().Padding(0,0,0,10)[ZoomOut];
        const auto Ranges=SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(FMargin(6,8))
            .OnClicked_Lambda([this](){if(PlannerCanvas)PlannerCanvas->ToggleRanges();return FReply::Handled();})
            [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(PlannerCanvas&&PlannerCanvas->ShowsRanges()
                ?PlannerLabel(TEXT("hideRanges"),TEXT("Hide Tower Ranges")):PlannerLabel(TEXT("showRanges"),TEXT("Show Tower Ranges")));})
                .Font(ButtonFont(11)).ColorAndOpacity(White).AutoWrapText(false).WrapTextAt(142.f).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping).Justification(ETextJustify::Center)];
        Tools->AddSlot().AutoHeight().Padding(0,0,0,10)[Ranges];
        const auto Expand=Button(PlannerLabel(TEXT("expand"),TEXT("Expand Yard")),[this]()
            {OpenPlannerExpansion();},
            [this](){const auto Offer=Product(TEXT("ENL"));return ViewingHome()&&!Battle()&&Offer&&Number(Offer,TEXT("owned"))<Number(Offer,TEXT("max"),6);});
        Tools->AddSlot().AutoHeight().Padding(0,0,0,10)[Expand];
        Tools->AddSlot().AutoHeight().Padding(2,4)[Text(TEXT("Click to pick up.\nClick again to place.\n\nDrag to look around.\n\nRight-click or Esc cancels a move."),11,Muted,false,142)];
        Tools->AddSlot().FillHeight(1).Padding(2,8)[SNew(SScrollBox)+SScrollBox::Slot()[LiveText([this]()
        {
            const auto Item=PlannerCanvas?Building(PlannerCanvas->GetInspectedBuildingId()):nullptr;
            return Item?String(Item,TEXT("name"))+TEXT("\n")+String(Item,TEXT("description")):TEXT("Turn on tower ranges to find gaps in your defenses.");
        },10,Muted,false,142)]];
        Tools->AddSlot().AutoHeight()[Button(TEXT("Building details"),[this]()
            {SelectedBuilding=String(PlannerState(),TEXT("building"));if(PC.IsValid())PC->SelectedBuilding=SelectedBuilding;ShowPopup(TEXT("Building"));})];
        const auto Map=SNew(SBox).WidthOverride(565).HeightOverride(425)[Canvas];
        Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Map]
            +SHorizontalBox::Slot().FillWidth(1).Padding(12,0,0,0)[Tools]];
        const auto Status=LiveText([this](){return PlannerCanvas?PlannerCanvas->GetStatusText():FString();},11,Ink,false,720);
        Body->AddSlot().AutoHeight().Padding(0,8,0,0)[SNew(SBox).HeightOverride(44)[SNew(SScrollBox)+SScrollBox::Slot()[Status]]];
        RecordLayoutProbe(TEXT("PlannerCanvas"),Canvas);RecordLayoutProbe(TEXT("PlannerTools"),Tools);
        RecordLayoutProbe(TEXT("PlannerStatus"),Status);RecordLayoutProbe(TEXT("PlannerZoomIn"),ZoomIn);RecordLayoutProbe(TEXT("PlannerZoomOut"),ZoomOut);
        RecordLayoutProbe(TEXT("PlannerRanges"),Ranges);RecordLayoutProbe(TEXT("PlannerExpand"),Expand);
        return Frame(Body,780,570);
    }
    void ShowArmy(int32 Tab,const FString& Id=TEXT(""),const FString& HatcheryId=TEXT(""))
    {
        ArmyTab=FMath::Clamp(Tab,0,2);
        if(!Id.IsEmpty())InspectedMonster=Id;
        if(!HatcheryId.IsEmpty())SelectedHatchery=HatcheryId;
        ResolveHatcherySelection();
        LockerPage=FMath::Max(1,static_cast<int32>(BYMUI::Number(MonsterDefinition(InspectedMonster),TEXT("sourcePage"),1)));
        ShowPopup(ArmyTab==0&&HasHCC()?TEXT("HatcheryControl"):TEXT("Army"));
    }
    void ShowPopup(const FString& Name)
    {
        if(Name==TEXT("ServerAdmin")&&!AdminAvailable())return;
        if(Popup==TEXT("ServerAdmin")&&Name!=Popup)ResetAdminView();
        if(Popup==TEXT("YardPlanner")&&Name!=Popup&&PlannerCanvas)PlannerCanvas->CancelSelection();
        if(Name!=TEXT("Store")&&Name!=TEXT("StoreConfirm"))bPlannerStoreReturn=false;
        if(Name!=TEXT("StoreConfirm"))StorePurchaseQuote.Reset();
        if(Name!=TEXT("LabConfirm"))LabQuote.Reset();
        if(Name!=TEXT("ChaosConfirm"))ChaosQuote.Reset();
        if(Name!=TEXT("EventsAttack"))CarnageAttackQuote.Reset();
        if(Name!=TEXT("Champions")&&Name!=TEXT("ChampionConfirm")&&Name!=TEXT("ChampionRename"))bNameNewChampionWhenReady=false;
        if(Name!=TEXT("ChampionConfirm")&&Name!=TEXT("ChampionRename")){ChampionQuote.Reset();ChampionRenameInput.Reset();}
        Popup=Name;bRefreshPopup=true;
        if(PC.IsValid())
        {
            // A shield warning preserves the queued champion/catapult/deployment
            // selection; cancelling placement here would invalidate the action.
            if(Name!=TEXT("ProtectionConfirm"))PC->CancelPlacement();
            PC->bHostAdminOpen=Name==TEXT("ServerAdmin");
            PC->bChampionNameOpen=Name==TEXT("ChampionRename");
            PC->bWorldMapOpen=Name==TEXT("Events")||Name==TEXT("EventsAttack")||Name==TEXT("InfernoMap")||Name==TEXT("InfernoMapAttack")||Name==TEXT("YardPlanner")||Name==TEXT("MapRoom")||Name==TEXT("MapAttack")||Name==TEXT("MapAbandon")||Name==TEXT("MapRelocate")||Name==TEXT("ProtectionConfirm");
            if(Name==TEXT("ServerAdmin")){NextAdminPoll=0;PollAdminSnapshot();}
            if(Name==TEXT("Rivals"))RequestRivalsPage(LadderPage);
            if(Name==TEXT("MapRoom")){RequestMap();NextMapRefresh=FPlatformTime::Seconds()+2.;}
        }
    }
    void ShowBunker(const FString& Id)
    {
        if(SelectedBunker!=Id)BunkerSelection.Reset();
        SelectedBunker=Id;ShowPopup(TEXT("Bunker"));
    }
    void ResetAdminView()
    {
        AdminSnapshot.Reset();AdminFeed.Reset();AdminInput.Reset();AdminError.Empty();AdminCommandResult.Empty();
        AdminHistory.Reset();AdminDraft.Empty();AdminHistoryIndex=0;AdminClearSequence=0;AdminRenderedSequence=-1;NextAdminPoll=0;
        bAdminFeedPaused=false;bAdminCommandFailed=false;
    }
    void ClosePopup(){CarnageAttackQuote.Reset();StorePurchaseQuote.Reset();LabQuote.Reset();ChaosQuote.Reset();ChampionQuote.Reset();ChampionRenameInput.Reset();bNameNewChampionWhenReady=false;if(PlannerCanvas)PlannerCanvas->CancelSelection();bPlannerStoreReturn=false;
        if(Popup==TEXT("ProtectionConfirm")&&PC.IsValid())PC->CancelProtectionAction();
        if(Popup==TEXT("ServerAdmin"))ResetAdminView();Popup.Empty();bRefreshPopup=true;if(PC.IsValid()){PC->bWorldMapOpen=false;PC->bHostAdminOpen=false;PC->bChampionNameOpen=false;}}

    void BuildRoot()
    {
        bGame=PC.IsValid()&&PC->bAuthenticated;
        if(bGame)BuildGame();else BuildLogin();
    }
    void Connect(bool Host)
    {
        if(!PC.IsValid()||!UsernameBox||!PasswordBox)return;
        FString Password=PasswordBox->GetText().ToString();const FString Username=UsernameBox->GetText().ToString();
        if(PC->IsMenuWorld())
        {
            UBYMGameInstance* GI=Cast<UBYMGameInstance>(PC->GetGameInstance());
            if(GI)
            {
                FString Error;const bool Ok=Host?GI->HostAndPlay(Username,Password,bCreateAccount,Error):GI->JoinHost(AddressBox->GetText().ToString(),Username,Password,bCreateAccount,Error);
                PC->StatusMessage=Ok?TEXT("Opening your yard..."):Error;PC->bConnecting=Ok;
            }
        }
        else PC->SubmitCredentials(Username,Password,bCreateAccount);
        PasswordBox->SetText(FText::GetEmpty());
        if(!Password.IsEmpty())FMemory::Memzero(Password.GetCharArray().GetData(),Password.GetCharArray().Num()*sizeof(TCHAR));Password.Empty();
    }
    FString StatusText()const
    {
        if(PC.IsValid())
        {
            const FString TargetStatus=PC->CatapultTargetStatus();
            // A target can die or the wallet can change between preview and
            // authority. Keep that host rejection visible while retargeting.
            if(PC->IsCatapultTargeting()&&PC->LastCommandOperation==TEXT("catapultFire")&&!PC->bLastCommandSucceeded&&!PC->StatusMessage.IsEmpty())return PC->StatusMessage;
            return TargetStatus.IsEmpty()?PC->StatusMessage:TargetStatus;
        }
#if WITH_DEV_AUTOMATION_TESTS
        return LayoutFixtureStatus;
#else
        return FString();
#endif
    }
    void BuildLogin(bool bForceMenu=false)
    {
        using namespace BYMUI;
        const bool Menu=bForceMenu||(PC.IsValid()&&PC->IsMenuWorld());
        // A fixed design canvas is scaled once by the outer ScaleBox. Labels
        // have intrinsic widths; only prose has an explicit wrapping width.
        TSharedRef<SVerticalBox> Form=SNew(SVerticalBox);
        Form->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(TEXT("ui/title.png"),360,111)];
        const TSharedRef<STextBlock> Title=SNew(STextBlock).Text(FText::FromString(TEXT("BACKYARD MONSTERS NXT")))
            .Font(Font(16,true)).ColorAndOpacity(Ink).AutoWrapText(false).Justification(ETextJustify::Center);
        RecordLayoutProbe(TEXT("Title"),Title);
        Form->AddSlot().AutoHeight().HAlign(HAlign_Fill).Padding(0,0,0,12)[Title];
        if(Menu)
        {
            Form->AddSlot().AutoHeight()[Text(TEXT("Host address"))];
            Form->AddSlot().AutoHeight().Padding(0,4,0,10)[SAssignNew(AddressBox,SEditableTextBox).Text(FText::FromString(GetDefault<UBYMSettings>()->HostAddress)).Font(Font(13)).Padding(8)];
        }
        Form->AddSlot().AutoHeight()[Text(TEXT("Username"))];
        Form->AddSlot().AutoHeight().Padding(0,4,0,10)[SAssignNew(UsernameBox,SEditableTextBox).Font(Font(13)).Padding(8)];
        Form->AddSlot().AutoHeight()[Text(TEXT("Password"))];
        Form->AddSlot().AutoHeight().Padding(0,4,0,10)[SAssignNew(PasswordBox,SEditableTextBox).IsPassword(true).Font(Font(13)).Padding(8)];
        const TSharedRef<SWidget> Caption=Text(TEXT("Create account on this host"));
        RecordLayoutProbe(TEXT("Caption"),Caption);
        Form->AddSlot().AutoHeight().HAlign(HAlign_Fill).Padding(0,0,0,6)
            [SNew(SCheckBox).HAlign(HAlign_Fill).IsChecked_Lambda([this](){return bCreateAccount?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){bCreateAccount=State==ECheckBoxState::Checked;})[Caption]];
        const TSharedRef<SWidget> Status=LiveText([this](){return StatusText();},11,Red,false,460);
        const TSharedRef<SScrollBox> StatusScroll=SNew(SScrollBox)+SScrollBox::Slot().Padding(0,4,8,4)[Status];
        RecordLayoutProbe(TEXT("Status"),StatusScroll);RecordLayoutProbe(TEXT("Paragraph"),Status);
        // Error/status text can be arbitrarily long. It scrolls inside the
        // remaining height and cannot push the sign-in actions out of the frame.
        Form->AddSlot().FillHeight(1).Padding(0,0,0,8)[StatusScroll];
        TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
        if(Menu)
        {
            Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Host & Play"),[this](){Connect(true);},[this](){return PC.IsValid()&&!PC->bConnecting;})];
            Actions->AddSlot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Join"),[this](){Connect(false);},[this](){return PC.IsValid()&&!PC->bConnecting;})];
        }
        else Actions->AddSlot().FillWidth(1)[Button(TEXT("Sign in"),[this](){Connect(false);},[this](){return PC.IsValid()&&!PC->bConnecting;})];
        RecordLayoutProbe(TEXT("Actions"),Actions);
        Form->AddSlot().AutoHeight()[Actions];
        Form->AddSlot().AutoHeight().Padding(0,8,0,0)[Text(FString::Printf(TEXT("Version %s | Return to the same host to continue your yard."),BYMBuildInfo::Version()),10,Muted,false,492)];
        if(!Menu)Form->AddSlot().AutoHeight().Padding(0,8,0,0)[Button(TEXT("Disconnect"),[this](){if(PC.IsValid())PC->LeaveServer();})];
        ChildSlot[SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
            +SOverlay::Slot().Padding(28)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Frame(Form,530,Menu?610:560)]]];
    }
    FString ExperienceTooltip()const
    {
        using namespace BYMUI;const auto XP=Experience();
        const int32 Level=FMath::Max(1,static_cast<int32>(Number(XP,TEXT("level"),1)));
        FString Result=String(Yard(),TEXT("name"),TEXT("Backyard Monsters"))+TEXT(" - Level ")+FString::FromInt(Level)
            +TEXT("\nExperience: ")+Count(Number(XP,TEXT("points")));
        if(Bool(XP,TEXT("atMaxLevel")))Result+=TEXT("\nMaximum player level reached");
        else Result+=TEXT("\n")+Count(Number(XP,TEXT("needed")))+TEXT(" to level ")+FString::FromInt(Level+1);
        return Result;
    }
    TSharedRef<SWidget> ExperienceHUD()
    {
        using namespace BYMUI;
        // assets.swf PointsBar_882: original background, cream fill and star.
        // The 10,12 canvas offset contains the star's rotated source bounds.
        // Shape584's local registration is (-18.95,-20.2), not its PNG corner.
        const FSlateRenderTransform StarTransform(FMatrix2x2(.91650390625f,-.39532470703125f,.39532470703125f,.91650390625f),FVector2f(0.f,0.f));
        return SNew(SBox).WidthOverride(237).HeightOverride(58)
            .ToolTipText_Lambda([this](){return FText::FromString(ExperienceTooltip());})
            [SNew(SOverlay)
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(10,12,0,0)
                    [SNew(SBox).WidthOverride(217).HeightOverride(33)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/582.png"))).Visibility(EVisibility::HitTestInvisible)]]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.3f,14.05f,0,0)
                    [SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(static_cast<float>(200.*FMath::Clamp(BYMUI::Number(Experience(),TEXT("progress")),0.,1.)));})
                        .HeightOverride(27.948074f).Visibility(EVisibility::HitTestInvisible)
                        [SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/553.png")))]]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(46,21.55f,0,0)
                    [SNew(SBox).WidthOverride(168).HeightOverride(20).Clipping(EWidgetClipping::ClipToBounds)
                        [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(BYMUI::String(Yard(),TEXT("name"),TEXT("Backyard Monsters")));})
                            .Font(ButtonFont(12)).ColorAndOpacity(White)]]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(7.05f,8.8f,0,0)
                    [SNew(SBox).WidthOverride(42).HeightOverride(42).Visibility(EVisibility::HitTestInvisible)
                        .RenderTransform(TOptional<FSlateRenderTransform>(StarTransform)).RenderTransformPivot(FVector2D(18.95/42.,20.2/42.))
                        [SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/584.png")))]]
                +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(9,22,0,0)
                    [SNew(SBox).WidthOverride(34).HeightOverride(20).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::HitTestInvisible)
                        [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(BYMUI::Count(FMath::Max(1.,BYMUI::Number(Experience(),TEXT("level"),1))));})
                            .Font(ButtonFont(12)).ColorAndOpacity(White)]]];
    }
    TSharedRef<SWidget> ResourceHUD()
    {
        using namespace BYMUI;
        TSharedRef<SVerticalBox> Bars=SNew(SVerticalBox);
        Bars->AddSlot().AutoHeight().Padding(0,0,0,3)[ExperienceHUD()];
        const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        const TCHAR* Names[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo")};
        for(int32 I=0;I<4;++I)
        {
            const FString Key=Keys[I];const FString Label=Names[I];const int32 ResourceIndex=I;
            Bars->AddSlot().AutoHeight().Padding(0,-5,0,0)
                [SNew(SBox).WidthOverride(UsingInfernoResources()?148:146).HeightOverride(UsingInfernoResources()?56:42).ToolTipText_Lambda([this,Key,Label,ResourceIndex](){const TCHAR* InfernoNames[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};return FText::FromString((UsingInfernoResources()?FString(InfernoNames[ResourceIndex]):Label)+TEXT(": ")+Count(Number(Object(Home(),TEXT("resources")),*Key))+TEXT(" / ")+Count(Number(Home(),TEXT("storageCapacity"))));})
                    [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image_Lambda([this,Key,ResourceIndex](){const TCHAR* InfernoKeys[]={TEXT("bones"),TEXT("coal"),TEXT("sulfur"),TEXT("magma")};return ImageBrush(UsingInfernoResources()?TEXT("derived/inferno/ui/resource_")+FString(InfernoKeys[ResourceIndex])+TEXT(".png"):TEXT("derived/ui/original/resource_")+Key+TEXT(".png"));}).Visibility(EVisibility::HitTestInvisible)]
                        +SOverlay::Slot().Padding(39,UsingInfernoResources()?23:14,5,0)
                            [SNew(STextBlock).Text_Lambda([this,Key](){return FText::FromString(Count(Number(Object(Home(),TEXT("resources")),*Key)));})
                                .Font(ButtonFont(12)).ColorAndOpacity(White)]]];
        }
        Bars->AddSlot().AutoHeight().Padding(8,3,0,0)[LiveText([this](){return TEXT("RP ")+Count(Number(Home(),TEXT("rp")))+(UsingInfernoResources()?TEXT("   UnderHall "):TEXT("   Town Hall "))+Count(Number(Home(),TEXT("townHallLevel"),1));},10,White,true)];
        const TSharedRef<SBorder> Panel=SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor::Transparent).Padding(0)
            .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})[Bars];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));
        return Panel;
    }
    int32 PublicStoreCombatMask(bool Attacker)const
    {
        const auto Fight=Battle();
        if(Fight)return FMath::Clamp(static_cast<int32>(BYMUI::Number(Fight,Attacker?TEXT("attackerStoreCombatMask"):TEXT("defenderStoreCombatMask"))),0,7);
        return Attacker?0:FMath::Clamp(static_cast<int32>(BYMUI::Number(Yard(),TEXT("storeCombatMask"))),0,7);
    }
    bool PublicStoreBoostVisible(const FString& Code,bool Attacker)const
    {
        if(Code==TEXT("TOD"))return !Attacker&&BYMUI::Bool(Battle()?Battle():Yard(),Battle()?TEXT("defenderTowerBoost"):TEXT("storeTowerBoost"));
        const int32 Bit=Code==TEXT("MOD")?1:Code==TEXT("MDOD")?2:Code==TEXT("MSOD")?4:0;
        return (PublicStoreCombatMask(Attacker)&Bit)!=0;
    }
    FString PublicStoreBoostLabel(const FString& Code,bool Attacker)const
    {
        FString Label=StoreProductText(Code);
        if(Label.IsEmpty())Label=Code==TEXT("MOD")?TEXT("Monster damage +25%"):Code==TEXT("MDOD")?TEXT("Monster damage taken -30%"):
            Code==TEXT("MSOD")?TEXT("Monster movement and attack rate +50%"):TEXT("Defensive tower damage +25%");
        const auto Fight=Battle();const FString Owner=Fight?BYMUI::String(Fight,Attacker?TEXT("attacker"):TEXT("defender")):BYMUI::String(Yard(),TEXT("id"));
        if(Owner==BYMUI::String(Snapshot,TEXT("selfId")))
        {
            const double Remaining=BYMUI::Number(Product(Code),TEXT("expiresAt"))-ServerNow();
            if(Remaining>0)Label+=TEXT(" - ")+BYMUI::Duration(Remaining)+TEXT(" remaining");
        }
        return Label;
    }
    TSharedRef<SWidget> PublicStoreBoostRow(bool Attacker)
    {
        const TSharedRef<SHorizontalBox> Row=SNew(SHorizontalBox);
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,6,0)
            [LiveText([this,Attacker](){return Battle()?(Attacker?TEXT("Attacker"):TEXT("Defender")):TEXT("Active");},9,BYMUI::White,true)];
        const TCHAR* Codes[]={TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD")};
        const TCHAR* Icons[]={TEXT("427"),TEXT("435"),TEXT("433"),TEXT("425")};
        for(int32 Index=0;Index<4;++Index)
        {
            const FString Code=Codes[Index],Texture=TEXT("source_client/shapes/")+FString(Icons[Index])+TEXT(".png");
            const TSharedRef<SWidget> Icon=SNew(SBox).WidthOverride(28).HeightOverride(28)
                .Visibility_Lambda([this,Code,Attacker](){return PublicStoreBoostVisible(Code,Attacker)?EVisibility::Visible:EVisibility::Collapsed;})
                .ToolTipText_Lambda([this,Code,Attacker](){return FText::FromString(PublicStoreBoostLabel(Code,Attacker));})[Image(Texture,28,28)];
            Row->AddSlot().AutoWidth().Padding(1,0)[Icon];
            RecordLayoutProbe(FName(*(FString(Attacker?TEXT("AttackerBoost_"):TEXT("DefenderBoost_"))+Code)),Icon);
        }
        return SNew(SBox).Visibility_Lambda([this,Attacker]()
            {return PublicStoreCombatMask(Attacker)!=0||PublicStoreBoostVisible(TEXT("TOD"),Attacker)?EVisibility::SelfHitTestInvisible:EVisibility::Collapsed;})[Row];
    }
    FString YardHeaderTitle()const
    {return IsAttacking()?TEXT("ATTACK IN PROGRESS"):Battle()?TEXT("UNDER ATTACK"):ViewingOwnInferno()?TEXT("YOUR INFERNO"):ViewingHome()?TEXT("YOUR YARD"):ViewingOwnedMapSite()?TEXT("YOUR TERRITORY"):TEXT("SCOUTING");}
    TSharedRef<SWidget> BattleHeader()
    {
        using namespace BYMUI;
        TSharedRef<SVerticalBox> Lines=SNew(SVerticalBox);
        const TSharedRef<SWidget> Title=LiveText([this](){return YardHeaderTitle();},13,White,true);
        const TSharedRef<SWidget> Caption=LiveText([this](){return IsAttacking()?(String(Battle(),TEXT("phase"))==TEXT("deploying")?TEXT("Choose monsters to deploy"):TEXT("Your monsters are attacking")):FString();},10,White,false,207);
        RecordLayoutProbe(TEXT("Title"),Title);RecordLayoutProbe(TEXT("Caption"),Caption);
        Lines->AddSlot().AutoHeight()[Title];
        Lines->AddSlot().AutoHeight().Padding(0,4,0,0)[Caption];
        Lines->AddSlot().AutoHeight().Padding(0,4,0,0)[LiveText([this]()
        {
            if(Battle())return TEXT("Time left: ")+Duration(Number(Battle(),TEXT("endsAt"))-ServerNow());
            const double Shield=Number(Yard(),TEXT("shieldUntil"))-ServerNow();return Shield>0?TEXT("Protected: ")+Duration(Shield):TEXT("No damage protection");
        },11,Gold)];
        Lines->AddSlot().AutoHeight().Padding(0,4,0,0)
            [SNew(SBox).Visibility_Lambda([this](){return Battle()&&!String(Battle(),TEXT("mapCellId")).IsEmpty()?EVisibility::Visible:EVisibility::Collapsed;})
                [LiveText([this](){return TEXT("Damage: ")+Count(Number(Battle(),TEXT("destructionPercent")))+TEXT("% / 90%");},11,Gold,true)]];
        Lines->AddSlot().AutoHeight().Padding(0,3,0,0)[PublicStoreBoostRow(false)];
        Lines->AddSlot().AutoHeight().Padding(0,3,0,0)[PublicStoreBoostRow(true)];
        Lines->AddSlot().AutoHeight().Padding(0,6,0,0)
            [SNew(SBox).Visibility_Lambda([this](){return !ViewingOwnYard()&&!ViewingOwnedMapSite()&&!IsAttacking()?EVisibility::Visible:EVisibility::Collapsed;})
                [Button(TEXT("Attack!"),[this]()
                {
                    if(String(Yard(),TEXT("id")).StartsWith(TEXT("carnage:")))
                    {const int32 Stage=ViewedCarnageStage();if(Stage>0)PrepareCarnageAttack(Stage);else OpenCarnage();return;}
                    if(Bool(Yard(),TEXT("inferno")))
                    {
                        int32 Stage=static_cast<int32>(Number(Yard(),TEXT("infernoStage")));
                        if(Stage==0)for(const auto& Value:Array(Inferno(),TEXT("stages")))if(Value&&Value->Type==EJson::Object&&String(Value->AsObject(),TEXT("yardId"))==String(Yard(),TEXT("id")))Stage=static_cast<int32>(Number(Value->AsObject(),TEXT("stage")));
                        if(Stage>0)PrepareInfernoAttack(Stage);
                        else if(InfernoMapEntry(String(Yard(),TEXT("id"))))PrepareInfernoMapAttack(String(Yard(),TEXT("id")));
                        else OpenInfernoMap();
                        return;
                    }
                    const auto Cell=ViewedMapCell();
                    if((Cell&&Number(Cell,TEXT("kind"))!=101)||Bool(Cell,TEXT("requiresMapAttack"))||Bool(Object(Snapshot,TEXT("rules")),TEXT("mapRoomParticipant")))
                    {
                        if(Cell&&Bool(Cell,TEXT("canAttack")))ConfirmMapAction(TEXT("MapAttack"),Cell);
                        else {if(PC.IsValid())PC->StatusMessage=String(Cell,TEXT("reason"),TEXT("Open the Map Room to review this target."));FocusMapCell(Cell);ShowPopup(TEXT("MapRoom"));}
                        return;
                    }
                    TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();R->SetStringField(TEXT("target"),String(Yard(),TEXT("id")));Command(TEXT("invade"),R);
                },[this](){if(String(Yard(),TEXT("id")).StartsWith(TEXT("carnage:")))return CarnageActionAvailable(ViewedCarnageStage(),true);return Yard().IsValid()&&!Battle().IsValid()&&Number(Yard(),TEXT("shieldUntil"))<=ServerNow();})]];
        return Wood(Lines,FMargin(14,10));
    }
    FString WorkerTooltip(int32 Index)const
    {
        using namespace BYMUI;const auto Worker=WorkerAt(Index);
        if(!Worker)return TEXT("Hire an extra worker");
        const FString State=String(Worker,TEXT("state"));
        if(State==TEXT("idle"))return Number(Object(Home(),TEXT("workers")),TEXT("toolsExpiresAt"))>ServerNow()?TEXT("Idle - Sharper Tools active"):TEXT("Idle");
        FString Label=State==TEXT("walking")?TEXT("Walking"):State==TEXT("repairing")?TEXT("Waiting for repairs")
            :State==TEXT("damaged")?TEXT("Waiting - repair the building")
            :String(Worker,TEXT("kind"))==TEXT("upgrade")?TEXT("Upgrading")
            :String(Worker,TEXT("kind"))==TEXT("mushroom")?TEXT("Clearing mushroom"):TEXT("Building");
        const auto Task=Building(String(Worker,TEXT("building")));
        if(Task)Label+=TEXT("\n")+String(Task,TEXT("name"));
        const double End=Number(Worker,State==TEXT("walking")?TEXT("arrivalAt"):TEXT("readyAt"));
        const double Remaining=End>0?FMath::Max(0.,End-ServerNow()):Number(Worker,TEXT("remaining"));
        if(Remaining>0)Label+=TEXT("\n")+Duration(Remaining);
        if(Number(Object(Home(),TEXT("workers")),TEXT("toolsExpiresAt"))>ServerNow())Label+=TEXT("\nSharper Tools active");
        return Label;
    }
    FString WorkerIconTexture()const
    {
        return BYMUI::Number(BYMUI::Object(Home(),TEXT("workers")),TEXT("toolsExpiresAt"))>ServerNow()
            ?TEXT("source_client/shapes/132.png"):TEXT("source_client/shapes/130.png");
    }
    TSharedRef<SWidget> WorkerHUD()
    {
        // UI_WORKERS uses the original 45px-spaced idle/busy/HIRE icons. The
        // host assigns jobs; clicking an owned icon only focuses its worker.
        ImageBrush(TEXT("source_client/shapes/2068.png"));ImageBrush(TEXT("source_client/shapes/2069.png"));
        ImageBrush(TEXT("source_client/shapes/2073.png"));ImageBrush(TEXT("source_client/shapes/2074.png"));
        ImageBrush(TEXT("source_client/shapes/130.png"));ImageBrush(TEXT("source_client/shapes/132.png"));
        TSharedRef<SVerticalBox> Icons=SNew(SVerticalBox);
        for(int32 Index=0;Index<(UsingInfernoResources()?1:5);++Index)
        {
            const TSharedRef<SWidget> Icon=SNew(SBox).WidthOverride(46).HeightOverride(43)
                [SNew(SOverlay)
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(0,1,0,0)
                        [SNew(SBox).WidthOverride(46).HeightOverride(41)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/2068.png")))]]
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(1,0,0,0)
                        [SNew(SBox).WidthOverride(43).HeightOverride(43)[SNew(SImage).Image_Lambda([this,Index]()
                        {
                            const auto Worker=WorkerAt(Index);
                            return ImageBrush(!Worker?TEXT("source_client/shapes/2074.png")
                                :BYMUI::String(Worker,TEXT("state"))==TEXT("idle")?TEXT("source_client/shapes/2069.png"):TEXT("source_client/shapes/2073.png"));
                        })]]
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(11,8,0,0)
                        [SNew(SBox).WidthOverride(28).HeightOverride(28).Visibility_Lambda([this,Index](){return WorkerAt(Index)?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
                            [SNew(SImage).Image_Lambda([this]()
                            {return ImageBrush(WorkerIconTexture());})]]
                    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                        [SNew(SBox).Visibility_Lambda([this,Index](){return WorkerAt(Index)?EVisibility::Collapsed:EVisibility::HitTestInvisible;})[Text(TEXT("HIRE"),9,BYMUI::Ink,true)]]];
            const TSharedRef<SButton> WorkerButton=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
                    .ToolTipText_Lambda([this,Index](){return FText::FromString(WorkerTooltip(Index));})
                    .IsEnabled_Lambda([this](){return Idle()&&ViewingOwnYard();})
                    .OnClicked_Lambda([this,Index]()
                    {
                        const auto Worker=WorkerAt(Index);
                        if(!Worker){StoreCategory=0;SelectedProduct=TEXT("BEW");ShowPopup(TEXT("Store"));}
                        else if(PC.IsValid())if(ABYMCameraPawn* Camera=Cast<ABYMCameraPawn>(PC->GetPawn()))Camera->FocusOnWorker(BYMUI::String(Worker,TEXT("id")));
                        return FReply::Handled();
                    })[Icon];
            Icons->AddSlot().AutoHeight().Padding(0,0,0,2)[WorkerButton];
            RecordLayoutProbe(FName(*FString::Printf(TEXT("Worker%d"),Index)),WorkerButton);
        }
        const TSharedRef<SBox> Panel=SNew(SBox).Visibility_Lambda([this]()
            {return ViewingOwnYard()&&!Battle()&&BYMUI::Object(Home(),TEXT("workers"))?EVisibility::Visible:EVisibility::Collapsed;})[Icons];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));RecordLayoutProbe(TEXT("Strip"),Panel);return Panel;
    }
    TSharedRef<SWidget> StoreIcon(const FString& Code)
    {
        TSharedRef<SOverlay> Layers=SNew(SOverlay);
        Layers->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(1,1,0,0)
            [SNew(SBox).WidthOverride(71).HeightOverride(71)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/364.png")))]];
        // Source store_icon frame8 (BIP) has no foreground illustration.
        FString Picture=BYMUI::String(Product(Code),TEXT("texture"));
        if(Code==TEXT("BEW"))Picture=TEXT("source_client/shapes/377.png");
        else if(Code==TEXT("ENL"))Picture=TEXT("source_client/shapes/379.png");
        else if(Code==TEXT("PRO1")&&Picture.IsEmpty())Picture=TEXT("source_client/shapes/411.png");
        else if(Code==TEXT("SP1"))Picture=TEXT("source_client/shapes/369.png");
        else if(Code==TEXT("SP2"))Picture=TEXT("source_client/shapes/371.png");
        else if(Code==TEXT("SP3"))Picture=TEXT("source_client/shapes/373.png");
        else if(Code==TEXT("SP4"))Picture=TEXT("source_client/shapes/375.png");
        if(!Picture.IsEmpty())
            Layers->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(1,Code==TEXT("ENL")?2:1,0,0)
                [SNew(SBox).WidthOverride(71).HeightOverride(71)[SNew(SImage).Image(ImageBrush(Picture))]];
        Layers->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)
            [SNew(SBox).WidthOverride(72).HeightOverride(72)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/367.png")))]];
        return SNew(SBox).WidthOverride(72).HeightOverride(73).Visibility(EVisibility::HitTestInvisible)[Layers];
    }
    TSharedRef<SWidget> ShinyHUD()
    {
        // UI_TOP.R5 uses the source Shiny gem and resource-bar background.
        // Its native button opens the supported store, never a payment page.
        const TSharedRef<SButton> Panel=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
            .ToolTipText(FText::FromString(TEXT("Shiny - open the General Store")))
            .IsEnabled_Lambda([this](){return Idle()&&ViewingOwnYard()&&!Battle();})
            .OnClicked_Lambda([this](){ShowPopup(TEXT("Store"));return FReply::Handled();})
            [SNew(SBox).WidthOverride(144).HeightOverride(41)
                [SNew(SOverlay)
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8,2,0,0)
                        [SNew(SBox).WidthOverride(125).HeightOverride(34)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/575.png")))]]
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                        [SNew(SBox).WidthOverride(40).HeightOverride(41)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/517.png")))]]
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(35,12,0,0)
                        [SNew(SBox).WidthOverride(95).HeightOverride(20).Clipping(EWidgetClipping::ClipToBounds)
                            [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(BYMUI::Count(BYMUI::Number(Shop(),TEXT("shiny"))));})
                                .Font(BYMUI::ButtonFont(11)).ColorAndOpacity(BYMUI::White)]]]];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));return Panel;
    }
    TArray<TSharedPtr<FJsonObject>> StoreProductEntries()const
    {
        TArray<TSharedPtr<FJsonObject>> Result;
        for(const auto& Value:BYMUI::Array(Shop(),TEXT("products")))
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Item=Value->AsObject();const FString Kind=BYMUI::String(Item,TEXT("kind")),Code=BYMUI::String(Item,TEXT("code"));
            if(StoreCategory==1&&Kind==TEXT("resource"))Result.Add(Item);
        }
        // Preserve the original main-yard Store groups, independent of host serialization order.
        if(StoreCategory==0)for(const TCHAR* Code:{TEXT("BEW"),TEXT("BST"),TEXT("ENL")})
            if(const auto Item=Product(Code))Result.Add(Item);
        if(StoreCategory==0)if(const auto Item=Product(TEXT("ENLI")))Result.Add(Item);
        if(StoreCategory==3)for(const TCHAR* Code:{TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD")})
            if(const auto Item=Product(Code))Result.Add(Item);
        if(StoreCategory==3)if(const auto Item=Product(TEXT("TODI")))Result.Add(Item);
        // STORE._grouping lists BR11 through BR43 before Improved Packing Skills.
        if(StoreCategory==1)if(const auto Packing=Product(TEXT("BIP")))Result.Add(Packing);
        // The original Speed Ups grouping places production and repair before
        // the three Hatchery stages; snapshot serialization order is not UI order.
        if(StoreCategory==2&&bStoreOverdrivePage)
            for(const TCHAR* Code:{TEXT("POD"),TEXT("FIX"),TEXT("HOD"),TEXT("HOD2"),TEXT("HOD3")})
                if(const auto Item=Product(Code))Result.Add(Item);
        if(StoreCategory==2&&bStoreOverdrivePage)
            for(const TCHAR* Code:{TEXT("HODI"),TEXT("HOD2I"),TEXT("HOD3I")})if(const auto Item=Product(Code))Result.Add(Item);
        return Result;
    }
    void SelectStoreProduct(const FString& Code)
    {
        for(const auto& Item:StoreProductEntries())if(BYMUI::String(Item,TEXT("code"))==Code)
        {SelectedProduct=Code;bRefreshPopup=true;return;}
    }
    FString StoreResourceName(const TSharedPtr<FJsonObject>& Item)const
    {
        const TCHAR* Names[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo")};
        const int32 Index=static_cast<int32>(BYMUI::Number(Item,TEXT("resource"),-1));
        const TCHAR* InfernoNames[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};
        return Index>=0&&Index<4?FString(BYMUI::String(Item,TEXT("resourceDomain"))==TEXT("inferno")?InfernoNames[Index]:Names[Index]):FString();
    }
    FString StoreProductText(const FString& Code,bool Description=false)const
    {
        using namespace BYMUI;const auto Item=Product(Code);
        const TCHAR* Key=Description?TEXT("description"):TEXT("name");
        FString Label=String(Item,Description?TEXT("descriptionTemplate"):TEXT("nameTemplate"));
        if(Label.IsEmpty())Label=String(Item,Key);
        const int32 Index=static_cast<int32>(Number(Item,TEXT("resource"),-1));
        const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        const double Quantity=Number(Item,TEXT("quantity")),Capacity=Number(Item,TEXT("capacity"));
        const bool InfernoBundle=String(Item,TEXT("resourceDomain"))==TEXT("inferno");
        const auto Wallet=InfernoBundle&&!ViewingOwnInferno()?Object(Inferno(),TEXT("resources")):Object(Home(),TEXT("resources"));
        const double Current=Index>=0&&Index<4?Number(Wallet,Keys[Index]):0;
        // Source description uses the raw10/50percent bundle for its strict
        // capacity comparison; the granted quantity is rounded independently.
        const FString BundleCode=Code.EndsWith(TEXT("I"))?Code.Left(Code.Len()-1):Code;
        const double RawBundle=BundleCode.EndsWith(TEXT("1"))?Capacity*.1:Capacity*.5;
        const bool NoRoom=BundleCode.EndsWith(TEXT("3"))?Current>=Capacity:Current+RawBundle>=Capacity;
        if(Description&&String(Item,TEXT("kind"))==TEXT("resource")&&NoRoom&&!String(Item,TEXT("noRoomDescription")).IsEmpty())Label=String(Item,TEXT("noRoomDescription"));
        Label.ReplaceInline(TEXT("{quantity}"),*Count(Quantity));Label.ReplaceInline(TEXT("{resource}"),*StoreResourceName(Item));
        Label.ReplaceInline(TEXT("{total}"),*Count(FMath::Min(Capacity,Current+Quantity)));
        Label.ReplaceInline(TEXT("{count}"),*Count(Number(Item,TEXT("repairCount"))));
        return PlainText(Label);
    }
    FString StoreProductOffer(const FString& Code)const
    {
        using namespace BYMUI;const auto Item=Product(Code);const FString Kind=String(Item,TEXT("kind"));
        if(Kind==TEXT("resource"))return Count(Number(Item,TEXT("quantity")))+TEXT(" ")+StoreResourceName(Item)+TEXT("  /  ")
            +Count(Number(Item,TEXT("price")))+TEXT(" Shiny  /  +")+Count(Number(Item,TEXT("xp")))+TEXT(" XP");
        if(Kind==TEXT("overdrive"))
        {
            FString Label=Count(Number(Item,TEXT("multiplier")))+TEXT("x hatching for ")+Duration(Number(Item,TEXT("durationSeconds")))
                +TEXT("  /  ")+Count(Number(Item,TEXT("price")))+TEXT(" Shiny");
            if(Bool(Item,TEXT("tieractive")))Label+=TEXT("  /  Active: ")+Duration(FMath::Max(0.,Number(Item,TEXT("expiresAt"))-ServerNow()));
            return Label;
        }
        if(Kind==TEXT("production"))
        {
            FString Label=Count(Number(Item,TEXT("multiplier")))+TEXT("x harvested resources for ")+Duration(Number(Item,TEXT("durationSeconds")))
                +TEXT("  /  ")+Count(Number(Item,TEXT("price")))+TEXT(" Shiny");
            if(Bool(Item,TEXT("active")))Label+=TEXT("  /  Active: ")+Duration(FMath::Max(0.,Number(Item,TEXT("expiresAt"))-ServerNow()));
            return Label;
        }
        if(Kind==TEXT("protection")||Kind==TEXT("combat")||Kind==TEXT("tools"))
        {
            FString Label=Duration(Number(Item,TEXT("durationSeconds")))+TEXT("  /  ")+Count(Number(Item,TEXT("price")))+TEXT(" Shiny");
            if(Bool(Item,TEXT("active")))Label+=TEXT("  /  Active: ")+Duration(FMath::Max(0.,Number(Item,TEXT("expiresAt"))-ServerNow()));
            if(Kind==TEXT("protection")&&Number(Item,TEXT("expectedShieldUntil"))>ServerNow())
                Label+=TEXT("  /  Current protection: ")+Duration(Number(Item,TEXT("expectedShieldUntil"))-ServerNow());
            return Label;
        }
        if(Kind==TEXT("repair"))return Count(Number(Item,TEXT("damagedCount")))+TEXT(" damaged buildings (")
            +Count(Number(Item,TEXT("repairCount")))+TEXT(" repairs in progress)  /  ")
            +Count(Number(Item,TEXT("price")))+TEXT(" Shiny");
        return TEXT("Purchased: ")+Count(Number(Item,TEXT("owned")))+TEXT(" / ")+Count(Number(Item,TEXT("max")))
            +TEXT("  /  ")+Count(Number(Item,TEXT("price")))+TEXT(" Shiny");
    }
    void PrepareStorePurchase(const FString& Code)
    {
        using namespace BYMUI;const auto Item=Product(Code);const FString Kind=String(Item,TEXT("kind"));
        if(!Idle()||!ViewingOwnYard()||Battle()||!Bool(Item,TEXT("canBuy"))
            ||(Kind!=TEXT("resource")&&Kind!=TEXT("overdrive")&&Kind!=TEXT("production")&&Kind!=TEXT("repair")&&Kind!=TEXT("protection")&&Kind!=TEXT("combat")&&Kind!=TEXT("tools")))return;
        StorePurchaseQuote=MakeShared<FJsonObject>();StorePurchaseQuote->SetStringField(TEXT("code"),Code);StorePurchaseQuote->SetStringField(TEXT("kind"),Kind);
        StorePurchaseQuote->SetStringField(TEXT("yardContext"),String(Yard(),TEXT("id")));
        StorePurchaseQuote->SetNumberField(TEXT("revision"),Number(Item,TEXT("revision")));
        StorePurchaseQuote->SetNumberField(TEXT("maxPrice"),Number(Item,TEXT("price")));
        if(Kind==TEXT("resource"))
        {
            StorePurchaseQuote->SetNumberField(TEXT("maxQuantity"),Number(Item,TEXT("quantity")));
            StorePurchaseQuote->SetNumberField(TEXT("capacity"),Number(Item,TEXT("capacity")));
        }
        if(Kind==TEXT("repair"))
        {
            StorePurchaseQuote->SetStringField(TEXT("repairKey"),String(Item,TEXT("repairKey")));
            StorePurchaseQuote->SetNumberField(TEXT("maxDamage"),Number(Item,TEXT("missingHealth")));
            StorePurchaseQuote->SetNumberField(TEXT("maxCount"),Number(Item,TEXT("damagedCount")));
        }
        if(Kind==TEXT("protection")||Kind==TEXT("combat")||Kind==TEXT("tools"))
            StorePurchaseQuote->SetNumberField(TEXT("expiresAt"),Number(Item,TEXT("expiresAt")));
        if(Kind==TEXT("protection"))StorePurchaseQuote->SetNumberField(TEXT("expectedShieldUntil"),Number(Item,TEXT("expectedShieldUntil")));
        SelectedProduct=Code;ShowPopup(TEXT("StoreConfirm"));
    }
    bool StorePurchaseCurrent()const
    {
        using namespace BYMUI;if(!StorePurchaseQuote||!Idle()||!ViewingOwnYard()||Battle())return false;
        if(String(StorePurchaseQuote,TEXT("yardContext"))!=String(Yard(),TEXT("id")))return false;
        const auto Item=Product(String(StorePurchaseQuote,TEXT("code")));
        if(!Bool(Item,TEXT("canBuy"))||String(Item,TEXT("kind"))!=String(StorePurchaseQuote,TEXT("kind"))
            ||Number(Item,TEXT("revision"))!=Number(StorePurchaseQuote,TEXT("revision"))
            ||Number(Item,TEXT("price"))>Number(StorePurchaseQuote,TEXT("maxPrice")))return false;
        if(String(StorePurchaseQuote,TEXT("kind"))==TEXT("resource"))
            return Number(Item,TEXT("quantity"))>0&&Number(Item,TEXT("quantity"))<=Number(StorePurchaseQuote,TEXT("maxQuantity"))
                &&Number(Item,TEXT("capacity"))==Number(StorePurchaseQuote,TEXT("capacity"));
        if(String(StorePurchaseQuote,TEXT("kind"))==TEXT("repair"))
            return !String(StorePurchaseQuote,TEXT("repairKey")).IsEmpty()
                &&String(Item,TEXT("repairKey"))==String(StorePurchaseQuote,TEXT("repairKey"))
                &&Number(Item,TEXT("damagedCount"))>0&&Number(Item,TEXT("damagedCount"))<=Number(StorePurchaseQuote,TEXT("maxCount"))
                &&Number(Item,TEXT("missingHealth"))>0&&Number(Item,TEXT("missingHealth"))<=Number(StorePurchaseQuote,TEXT("maxDamage"));
        const FString Kind=String(Item,TEXT("kind"));
        if(Kind==TEXT("protection")||Kind==TEXT("combat")||Kind==TEXT("tools"))
            return Number(Item,TEXT("expiresAt"))==Number(StorePurchaseQuote,TEXT("expiresAt"))
                &&(Kind!=TEXT("protection")||Number(Item,TEXT("expectedShieldUntil"))==Number(StorePurchaseQuote,TEXT("expectedShieldUntil")));
        return Kind==TEXT("overdrive")||Kind==TEXT("production");
    }
    void ConfirmStorePurchase()
    {
        if(!StorePurchaseCurrent())return;
        const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
        Request->SetStringField(TEXT("code"),BYMUI::String(StorePurchaseQuote,TEXT("code")));
        Request->SetNumberField(TEXT("revision"),BYMUI::Number(StorePurchaseQuote,TEXT("revision")));
        Request->SetNumberField(TEXT("maxPrice"),BYMUI::Number(StorePurchaseQuote,TEXT("maxPrice")));
        if(BYMUI::String(StorePurchaseQuote,TEXT("kind"))==TEXT("resource"))
        {
            Request->SetNumberField(TEXT("maxQuantity"),BYMUI::Number(StorePurchaseQuote,TEXT("maxQuantity")));
            Request->SetNumberField(TEXT("capacity"),BYMUI::Number(StorePurchaseQuote,TEXT("capacity")));
        }
        if(BYMUI::String(StorePurchaseQuote,TEXT("kind"))==TEXT("repair"))
        {
            Request->SetStringField(TEXT("repairKey"),BYMUI::String(StorePurchaseQuote,TEXT("repairKey")));
            Request->SetNumberField(TEXT("maxDamage"),BYMUI::Number(StorePurchaseQuote,TEXT("maxDamage")));
            Request->SetNumberField(TEXT("maxCount"),BYMUI::Number(StorePurchaseQuote,TEXT("maxCount")));
        }
        const FString Kind=BYMUI::String(StorePurchaseQuote,TEXT("kind"));
        if(Kind==TEXT("protection")||Kind==TEXT("combat")||Kind==TEXT("tools"))
            Request->SetNumberField(TEXT("expiresAt"),BYMUI::Number(StorePurchaseQuote,TEXT("expiresAt")));
        if(Kind==TEXT("protection"))Request->SetNumberField(TEXT("expectedShieldUntil"),BYMUI::Number(StorePurchaseQuote,TEXT("expectedShieldUntil")));
        Command(TEXT("shopBuy"),Request);
    }
    FString HatcheryOverdriveStatus()const
    {
        using namespace BYMUI;const auto Boost=Object(Shop(),TEXT("overdrive"));const double Multiplier=Number(Boost,TEXT("multiplier"),1);
        if(Multiplier<=1)return TEXT("Hatchery Overdrive: inactive");
        const double Remaining=Number(Boost,TEXT("expiresAt"))-ServerNow();
        if(Remaining<=0)return TEXT("Hatchery Overdrive: updating boost status...");
        return TEXT("Hatchery Overdrive: ")+Count(Multiplier)+TEXT("x  -  ")+Duration(Remaining)+TEXT(" remaining");
    }
    FString ProductionOverdriveStatus()const
    {
        using namespace BYMUI;const auto Boost=Object(Shop(),TEXT("productionOverdrive"));const double Multiplier=Number(Boost,TEXT("multiplier"),1);
        if(Multiplier<=1)return TEXT("Production Overdrive: inactive");
        const double Remaining=Number(Boost,TEXT("expiresAt"))-ServerNow();
        if(Remaining<=0)return TEXT("Production Overdrive: updating boost status...");
        return TEXT("Production Overdrive: ")+Count(Multiplier)+TEXT("x harvests  -  ")+Duration(Remaining)+TEXT(" remaining");
    }
    void OpenStoreConsumable(const FString& Code)
    {
        if(!Idle()||!ViewingOwnYard()||Battle()||!Product(Code))return;
        const FString Kind=BYMUI::String(Product(Code),TEXT("kind"));
        StoreCategory=Kind==TEXT("tools")?0:(Kind==TEXT("protection")||Kind==TEXT("combat"))?3:2;
        bStoreOverdrivePage=true;SelectedProduct=Code;ShowPopup(TEXT("Store"));
    }
    void StartAllRepairs()
    {
        if(!Idle()||!ViewingOwnYard()||Battle()||!BYMUI::Bool(Shop(),TEXT("canStartAllRepairs")))return;
        Command(TEXT("repairAll"),MakeShared<FJsonObject>());
    }
    void OpenHatcheryOverdrive()
    {
        OpenStoreConsumable(ViewingOwnInferno()?TEXT("HODI"):TEXT("HOD"));
    }
    TSharedRef<SWidget> HatcheryOverdriveBar(float Width)
    {
        const TSharedRef<SWidget> Clock=LiveText([this](){return HatcheryOverdriveStatus();},11,BYMUI::Ink,true,Width-200);
        const TSharedRef<SWidget> Shortcut=Button(TEXT("Hatchery Overdrive"),[this](){OpenHatcheryOverdrive();},[this]()
            {return ViewingOwnYard()&&!Battle()&&Product(ViewingOwnInferno()?TEXT("HODI"):TEXT("HOD")).IsValid()&&BYMUI::Number(BYMUI::Object(Shop(),TEXT("overdrive")),TEXT("multiplier"),1)<10;});
        RecordLayoutProbe(TEXT("OverdriveClock"),Clock);RecordLayoutProbe(TEXT("OverdriveShortcut"),Shortcut);
        return SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Clock]
            +SHorizontalBox::Slot().AutoWidth().Padding(8,0,0,0)[Shortcut];
    }
    TSharedRef<SWidget> ProtectionConfirmationDialog()
    {
        using namespace BYMUI;const auto Body=DialogBody(TEXT("End damage protection?"));
        Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,4,0,12)[StoreIcon(TEXT("PRO1"))];
        const TSharedRef<SWidget> Warning=LiveText([this]()
        {
            const double Remaining=PC.IsValid()?FMath::Max(0.,PC->PendingProtectionUntil-ServerNow()):0;
            return TEXT("You have ")+Duration(Remaining)+TEXT(" of damage protection remaining.\n\nYour first successful monster deployment, champion deployment or Catapult shot ends all of it, including protection bought with Shiny. Scouting or cancelling without a successful hostile action keeps your protection.");
        },13,Ink,false,550);
        Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Warning];
        const TSharedRef<SWidget> Status=LiveText([this]()
        {return PC.IsValid()&&PC->ProtectionConfirmationCurrent()?FString(TEXT("Continue only if you want to give up that protection when you attack.")):FString(TEXT("Your protection or selected battle changed. Close this warning and choose the action again."));},11,Red,false,550);
        const TSharedRef<SScrollBox> StatusScroll=SNew(SScrollBox)+SScrollBox::Slot()[Status];
        Body->AddSlot().FillHeight(1).Padding(0,0,0,12)[StatusScroll];
        const TSharedRef<SWidget> Cancel=Button(TEXT("Keep protection"),[this](){DismissPlanetOrPopup();});
        const TSharedRef<SWidget> Confirm=Button(TEXT("Continue attack"),[this]()
        {if(PC.IsValid()&&PC->ConfirmProtectionAction())ClosePopup();},[this](){return PC.IsValid()&&PC->ProtectionConfirmationCurrent();});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Cancel]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),StatusScroll);
        RecordLayoutProbe(TEXT("ProtectionWarning"),Warning);RecordLayoutProbe(TEXT("ProtectionCancel"),Cancel);RecordLayoutProbe(TEXT("ProtectionConfirm"),Confirm);
        return Frame(Body,610,470);
    }
    TSharedRef<SWidget> StoreConfirmationDialog()
    {
        using namespace BYMUI;const FString Code=String(StorePurchaseQuote,TEXT("code"));
        const auto Body=DialogBody(TEXT("Confirm purchase"));
        const TSharedRef<SWidget> ArtWidget=StoreIcon(Code);
        Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,4,0,12)[ArtWidget];
        const TSharedRef<SWidget> Offer=LiveText([this,Code](){return StoreProductText(Code)+TEXT("\n\n")+StoreProductOffer(Code);},14,Ink,true,550);
        Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Offer];
        Body->AddSlot().AutoHeight().Padding(0,0,0,12)[LiveText([this](){return TEXT("Shiny balance: ")+Count(Number(Shop(),TEXT("shiny")));},12,Ink,false,550)];
        const TSharedRef<SWidget> Status=LiveText([this,Code]()
        {
            if(!Idle())return FString(TEXT("Waiting for the host..."));
            if(!StorePurchaseCurrent())
            {
                const FString Reason=String(Product(Code),TEXT("reason"));
                return Reason.IsEmpty()?FString(TEXT("This offer changed. Return to the store and review it again.")):Reason;
            }
            if(String(Product(Code),TEXT("kind"))==TEXT("resource"))return FString(TEXT("Adds the listed resources and XP. If storage fills meanwhile, a Fill purchase becomes smaller and cheaper."));
            if(String(Product(Code),TEXT("kind"))==TEXT("production"))return FString(TEXT("Starts immediately. Each completed harvester batch and owned territory income grants twice the resources for 12 hours. The timer continues while offline or production is paused."));
            if(String(Product(Code),TEXT("kind"))==TEXT("repair"))return FString(TEXT("Restores the damaged buildings in your home yard to full health. Construction, upgrades and training keep their remaining work. The host recalculates the repair price before charging."));
            if(String(Product(Code),TEXT("kind"))==TEXT("protection"))return FString(TEXT("Adds this duration to your remaining damage protection. Each protection offer can be active only once. Starting a hostile action ends all remaining protection, including purchased protection, after your confirmation."));
            if(String(Product(Code),TEXT("kind"))==TEXT("combat"))return FString(TEXT("Starts immediately. This boost cannot be bought again while active. Its timer continues offline. The host applies it only to the matching monsters or defensive towers."));
            if(String(Product(Code),TEXT("kind"))==TEXT("tools"))return FString(TEXT("Starts immediately for seven days. New building upgrades begin with 20% of their upgrade work completed. Existing work, construction and repairs keep their current duration. Workers wear the original yellow hats while active."));
            return FString(TEXT("Starts immediately for every Hatchery. Active tiers keep their own timers; only the strongest tier applies."));
        },11,Muted,false,550);
        const TSharedRef<SScrollBox> StatusScroll=SNew(SScrollBox)+SScrollBox::Slot()[Status];
        Body->AddSlot().FillHeight(1).Padding(0,0,0,12)[StatusScroll];
        const TSharedRef<SWidget> Cancel=Button(TEXT("Back to store"),[this](){ShowPopup(TEXT("Store"));});
        const TSharedRef<SWidget> Confirm=Button(TEXT("Confirm purchase"),[this](){ConfirmStorePurchase();},[this](){return StorePurchaseCurrent();});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Cancel]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),StatusScroll);
        RecordLayoutProbe(TEXT("StoreOffer"),Offer);RecordLayoutProbe(TEXT("StoreConfirm"),Confirm);RecordLayoutProbe(TEXT("StoreCancel"),Cancel);RecordLayoutProbe(TEXT("StoreArt"),ArtWidget);
        return Frame(Body,610,500);
    }
    TSharedRef<SWidget> StoreDialog()
    {
        using namespace BYMUI;
        if(StoreCategory==2&&!bStoreOverdrivePage)return SpeedupStoreDialog();
        const auto Products=StoreProductEntries();
        if(!Products.ContainsByPredicate([this](const TSharedPtr<FJsonObject>& Item){return String(Item,TEXT("code"))==SelectedProduct;}))
            SelectedProduct=Products.IsEmpty()?FString():String(Products[0],TEXT("code"));
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("General Store"));
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[StoreTabs()];
        if(StoreCategory==2)Body->AddSlot().AutoHeight().Padding(0,0,0,8)[SpeedupPages()];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(TEXT("Shiny balance"),13,Ink,true)]
                +SHorizontalBox::Slot().AutoWidth()[Image(TEXT("source_client/shapes/517.png"),24,25)]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0,0,0)
                    [LiveText([this](){return Count(Number(Shop(),TEXT("shiny")))+TEXT(" Shiny");},13,Ink,true)]];
        if(StoreCategory==0)Body->AddSlot().AutoHeight().Padding(0,0,0,8)[LiveText([this]()
        {const auto W=Object(Home(),TEXT("workers"));return TEXT("Workers: ")+Count(Number(W,TEXT("available")))+TEXT(" / ")+Count(Number(W,TEXT("total")))+TEXT(" available");},11,Muted,false,720)];
        if(StoreCategory==2)
        {
            const TSharedRef<SWidget> Clocks=LiveText([this](){return (ViewingOwnInferno()?FString():ProductionOverdriveStatus()+TEXT("\n"))+HatcheryOverdriveStatus();},11,Ink,true,720);
            Body->AddSlot().AutoHeight().Padding(0,0,0,8)[Clocks];RecordLayoutProbe(TEXT("StoreBoostClocks"),Clocks);
        }
        TSharedRef<SScrollBox> Items=SNew(SScrollBox);
        for(const auto& Item:Products)
        {
            const FString Code=String(Item,TEXT("code"));const TSharedRef<SWidget> ArtWidget=StoreIcon(Code);
            const TSharedRef<SWidget> Title=LiveText([this,Code](){return StoreProductText(Code);},14,Ink,true,570);
            const TSharedRef<SWidget> Description=LiveText([this,Code](){return StoreProductText(Code,true);},11,Muted,false,570);
            const TSharedRef<SWidget> Row=SNew(SBorder).BorderImage(WhiteBrush()).Padding(2).BorderBackgroundColor(SelectedProduct==Code?Gold:Paper)
                [SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(10).IsFocusable(false)
                    .OnClicked_Lambda([this,Code](){SelectStoreProduct(Code);return FReply::Handled();})
                    [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,15,0)[ArtWidget]
                        +SHorizontalBox::Slot().FillWidth(1)[SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight()[Title]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Description]
                            +SVerticalBox::Slot().AutoHeight()[LiveText([this,Code](){return StoreProductOffer(Code);},10,Ink,false,570)]]]];
            Items->AddSlot().Padding(0,0,4,8)[Row];RecordLayoutProbe(FName(*(TEXT("StoreRow_")+Code)),Row);RecordLayoutProbe(FName(*(TEXT("StoreArt_")+Code)),ArtWidget);
            RecordLayoutProbe(FName(*(TEXT("StoreTitle_")+Code)),Title);RecordLayoutProbe(FName(*(TEXT("StoreDescription_")+Code)),Description);
        }
        if(Products.IsEmpty())Items->AddSlot()[Text(TEXT("The host is loading these General Store offers."),12,Muted,false,710)];
        Body->AddSlot().FillHeight(1)[Items];RecordLayoutProbe(TEXT("StoreList"),Items);
        const TSharedRef<SWidget> Status=LiveText([this]()
        {
            if(!ViewingOwnYard())return FString(TEXT("Return to your yard to use the General Store."));
            // FIX can repair a damaged General Store. Its own authoritative
            // availability/reason must not be replaced by another product's gate.
            return String(Product(SelectedProduct),TEXT("reason"));
        },11,Red,false,710);
        const TSharedRef<SScrollBox> StatusScroll=SNew(SScrollBox)+SScrollBox::Slot()[Status];
        Body->AddSlot().AutoHeight().Padding(0,8)[SNew(SBox).MaxDesiredHeight(58)[StatusScroll]];
        const auto Selected=Product(SelectedProduct);const FString Code=SelectedProduct;
        const int32 ExpectedLevel=static_cast<int32>(Number(Selected,TEXT("owned")));const int64 Quote=static_cast<int64>(Number(Selected,TEXT("price")));
        const bool Consumable=!String(Selected,TEXT("kind")).IsEmpty();
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[LiveText([this,Code](){return StoreProductText(Code)+TEXT(" - ")+Count(Number(Product(Code),TEXT("price")))+TEXT(" Shiny");},13,Ink,true,720)];
        TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
        if(bPlannerStoreReturn)Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Back to Yard Planner"),[this](){ReturnToPlannerFromStore();},[this](){return bPlannerStoreReturn&&PlannerAvailable();})];
        if(Code==TEXT("FIX"))
        {
            const TSharedRef<SWidget> Start=Button(TEXT("Start all repairs (free)"),[this](){StartAllRepairs();},
                [this](){return ViewingOwnYard()&&!Battle()&&Bool(Shop(),TEXT("canStartAllRepairs"));});
            Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[SNew(SBox).ToolTipText_Lambda([this](){return FText::FromString(BYMUI::String(Shop(),TEXT("startAllRepairsReason")));})[Start]];
            RecordLayoutProbe(TEXT("StartAllRepairs"),Start);
        }
        else if(!ViewingOwnInferno())Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Decorations"),[this](){BuildGroup=4;BuildPage=0;ShowPopup(TEXT("Construction"));})];
        const TSharedRef<SWidget> Buy=Button(Code==TEXT("FIX")?TEXT("Review instant repair"):Consumable?TEXT("Review purchase"):TEXT("Buy"),[this,Code,ExpectedLevel,Consumable]()
        {
            if(Consumable){PrepareStorePurchase(Code);return;}
            TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();R->SetStringField(TEXT("code"),Code);R->SetNumberField(TEXT("expectedLevel"),ExpectedLevel);Command(TEXT("shopBuy"),R);
        },[this,Code,ExpectedLevel,Quote,Consumable]()
        {
            const auto Current=Product(Code);return ViewingOwnYard()&&!Battle()&&Bool(Current,TEXT("canBuy"))
                &&(Consumable||(Number(Current,TEXT("owned"))==ExpectedLevel&&Number(Current,TEXT("price"))==Quote));
        });
        Actions->AddSlot().FillWidth(1).Padding(5,0,0,0)[Buy];Body->AddSlot().AutoHeight()[Actions];
        RecordLayoutProbe(TEXT("StoreBuy"),Buy);RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),StatusScroll);
        return Frame(Body,780,650);
    }
    TSharedRef<SWidget> StoreTabs()
    {
        const TSharedRef<SHorizontalBox> Tabs=SNew(SHorizontalBox);
        const TCHAR* Names[]={TEXT("Construction"),TEXT("Resources"),TEXT("Speed Ups"),TEXT("Combat")};
        for(int32 Index=0;Index<4;++Index)
        {
            if(Index==3&&!Product(TEXT("PRO1"))&&!Product(TEXT("MOD")))continue;
            if(Index==1&&!Product(TEXT("BIP"))&&!Product(TEXT("BR11")))continue;
            if(Index==2&&(!Shop()||(!Shop()->HasField(TEXT("speedups"))&&!Product(TEXT("HOD"))&&!Product(TEXT("POD"))&&!Product(TEXT("FIX")))))continue;
            const TSharedRef<SWidget> Tab=Button((StoreCategory==Index?TEXT("[ "):TEXT(""))+FString(Names[Index])+(StoreCategory==Index?TEXT(" ]"):TEXT("")),
                [this,Index](){StoreCategory=Index;bRefreshPopup=true;});
            Tabs->AddSlot().FillWidth(1).Padding(3,0)[Tab];RecordLayoutProbe(FName(*FString::Printf(TEXT("StoreTab%d"),Index)),Tab);
        }
        return Tabs;
    }
    TSharedRef<SWidget> SpeedupPages()
    {
        const TSharedRef<SHorizontalBox> Pages=SNew(SHorizontalBox);
        Pages->AddSlot().FillWidth(1).Padding(3,0)[Button(bStoreOverdrivePage?TEXT("Work speed ups"):TEXT("[ Work speed ups ]"),[this](){bStoreOverdrivePage=false;bRefreshPopup=true;})];
        const TSharedRef<SWidget> Overdrive=Button(bStoreOverdrivePage?TEXT("[ Boosts & Repairs ]"):TEXT("Boosts & Repairs"),[this](){bStoreOverdrivePage=true;bRefreshPopup=true;},[this](){return Product(TEXT("HOD")).IsValid()||Product(TEXT("POD")).IsValid()||Product(TEXT("FIX")).IsValid();});
        Pages->AddSlot().FillWidth(1).Padding(3,0)[Overdrive];RecordLayoutProbe(TEXT("StoreOverdrivePage"),Overdrive);return Pages;
    }
    FString MonsterWorkSpeedupBuilding()const
    {
        const FString Kind=ArmyTab==1?TEXT("unlock"):ArmyTab==2?TEXT("research"):FString();
        if(Kind.IsEmpty())return FString();
        for(const auto& Value:BYMUI::Array(Shop(),TEXT("speedups")))if(Value&&Value->Type==EJson::Object)
        {
            const auto Job=Value->AsObject();
            if(BYMUI::String(Job,TEXT("kind"))==Kind&&BYMUI::String(Job,TEXT("monster"))==InspectedMonster)
                return BYMUI::String(Job,TEXT("building"));
        }
        return FString();
    }
    void OpenBuildingSpeedup(const FString& Id)
    {
        if(!Idle()||!ViewingOwnYard()||Battle()||!SpeedupJob(Id))return;
        SpeedupBuilding=Id;StoreCategory=2;bStoreOverdrivePage=false;ShowPopup(TEXT("Store"));
    }
    bool StoreSpeedupCurrent(const FString& BuildingId,const FString& JobId,const FString& Kind,const FString& Code,int32 Revision,int64 Quote)const
    {
        using namespace BYMUI;const auto CurrentJob=SpeedupJob(BuildingId),CurrentOption=SpeedupOption(BuildingId,Code);
        return Idle()&&ViewingOwnYard()&&!Battle()&&Bool(CurrentOption,TEXT("canBuy"))&&String(CurrentJob,TEXT("job"))==JobId
            &&String(CurrentJob,TEXT("kind"))==Kind&&Number(CurrentJob,TEXT("revision"))==Revision&&Number(CurrentOption,TEXT("price"))<=Quote;
    }
    void UseStoreSpeedup(const FString& BuildingId,const FString& JobId,const FString& Kind,const FString& Code,int32 Revision,int64 Quote)
    {
        if(!StoreSpeedupCurrent(BuildingId,JobId,Kind,Code,Revision,Quote))return;
        const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),BuildingId);
        Request->SetStringField(TEXT("job"),JobId);Request->SetStringField(TEXT("kind"),Kind);Request->SetStringField(TEXT("code"),Code);
        Request->SetNumberField(TEXT("revision"),Revision);Request->SetNumberField(TEXT("maxPrice"),Quote);Command(TEXT("shopSpeedup"),Request);
    }
    TSharedRef<SWidget> SpeedupStoreDialog()
    {
        using namespace BYMUI;const auto Jobs=Array(Shop(),TEXT("speedups"));
        if(!SpeedupJob(SpeedupBuilding))
        {
            SpeedupBuilding.Empty();
            if(Jobs.Num()>0&&Jobs[0].IsValid()&&Jobs[0]->Type==EJson::Object)SpeedupBuilding=String(Jobs[0]->AsObject(),TEXT("building"));
        }
        if(!SpeedupOption(SpeedupBuilding,SpeedupCode))SpeedupCode=TEXT("SP1");
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("General Store"));
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[StoreTabs()];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[SpeedupPages()];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[LiveText([this](){return TEXT("Shiny balance: ")+Count(Number(Shop(),TEXT("shiny")));},13,Ink,true,720)];
        TSharedRef<SScrollBox> Targets=SNew(SScrollBox);
        for(const auto& V:Jobs)
        {
            if(!V.IsValid()||V->Type!=EJson::Object)continue;const auto J=V->AsObject();const FString Id=String(J,TEXT("building"));
            Targets->AddSlot().Padding(0,0,4,4)
                [SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(7).IsFocusable(false)
                    .OnClicked_Lambda([this,Id](){SpeedupBuilding=Id;bRefreshPopup=true;return FReply::Handled();})
                    [LiveText([this,Id]()
                    {
                        const auto Current=SpeedupJob(Id);
                        return (SpeedupBuilding==Id?TEXT("[ "):TEXT(""))+String(Current,TEXT("name"))
                            +TEXT(" - ")+Duration(Number(Current,TEXT("remaining")))+(SpeedupBuilding==Id?TEXT(" ]"):TEXT(""));
                    },12,Ink,true,690)]];
        }
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[SNew(SBox).MaxDesiredHeight(100)[Targets]];
        TSharedRef<SScrollBox> Options=SNew(SScrollBox);
        for(const auto& V:Array(SpeedupJob(SpeedupBuilding),TEXT("options")))
        {
            if(!V.IsValid()||V->Type!=EJson::Object)continue;const auto Option=V->AsObject();const FString Code=String(Option,TEXT("code")),TargetId=SpeedupBuilding;
            Options->AddSlot().Padding(0,0,4,6)
                [SNew(SBorder).BorderImage(WhiteBrush()).Padding(2).BorderBackgroundColor(SpeedupCode==Code?Gold:Paper)
                    [SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(8).IsFocusable(false)
                        .OnClicked_Lambda([this,Code](){SpeedupCode=Code;bRefreshPopup=true;return FReply::Handled();})
                        [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,14,0)[StoreIcon(Code)]
                            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                                [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Text(String(Option,TEXT("name")),14,Ink,true,570)]
                                    +SVerticalBox::Slot().AutoHeight().Padding(0,6)[LiveText([this,TargetId,Code](){return Count(Number(SpeedupOption(TargetId,Code),TEXT("price")))+TEXT(" Shiny");},12,Ink,true,570)]
                                    +SVerticalBox::Slot().AutoHeight()[LiveText([this,TargetId,Code](){return String(SpeedupOption(TargetId,Code),TEXT("reason"));},11,Muted,false,570)]]]]];
        }
        if(Jobs.IsEmpty())Options->AddSlot()[Text(TEXT("Select a building with repairs, construction, upgrades, Monster Locker unlocking or Academy research in progress to use a speed-up."),12,Muted,false,710)];
        Body->AddSlot().FillHeight(1)[Options];
        const auto Job=SpeedupJob(SpeedupBuilding),Option=SpeedupOption(SpeedupBuilding,SpeedupCode);
        const FString BuildingId=SpeedupBuilding,Code=SpeedupCode,JobId=String(Job,TEXT("job")),Kind=String(Job,TEXT("kind"));
        const int32 Revision=static_cast<int32>(Number(Job,TEXT("revision")));
        const int64 Quote=static_cast<int64>(Number(Option,TEXT("price")));
        const TSharedRef<SWidget> Message=LiveText([this,BuildingId,Code]()
        {
            if(!ViewingOwnYard())return FString(TEXT("Return to your yard to use a speed-up."));
            if(!SpeedupJob(BuildingId))return FString(TEXT("This work has finished or changed."));
            return String(SpeedupOption(BuildingId,Code),TEXT("reason"));
        },11,Red,false,710);
        const TSharedRef<SScrollBox> Status=SNew(SScrollBox)+SScrollBox::Slot()[Message];
        Body->AddSlot().AutoHeight().Padding(0,8)[SNew(SBox).MaxDesiredHeight(48)[Status]];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[LiveText([this,BuildingId,Code]()
            {const auto Current=SpeedupOption(BuildingId,Code);return String(Current,TEXT("name"))+TEXT(" - ")+Count(Number(Current,TEXT("price")))+TEXT(" Shiny");},13,Ink,true,720)];
        const TSharedRef<SWidget> Use=Button(TEXT("Use speed-up"),[this,BuildingId,JobId,Kind,Code,Revision,Quote]()
            {
                UseStoreSpeedup(BuildingId,JobId,Kind,Code,Revision,Quote);
            },[this,BuildingId,JobId,Kind,Code,Revision,Quote]()
            {return StoreSpeedupCurrent(BuildingId,JobId,Kind,Code,Revision,Quote);});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){StoreCategory=0;bRefreshPopup=true;})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Use];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),Status);RecordLayoutProbe(TEXT("UseSpeedup"),Use);
        return Frame(Body,780,650);
    }
    TSharedRef<SWidget> MushroomDialog()
    {
        using namespace BYMUI;const FString Id=SelectedBuilding;
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Mushroom"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(TEXT("buildingthumbs/7.png"),110,100)];
        Details->AddSlot().AutoHeight().Padding(0,8)[Text(TEXT("Send an available worker to clear this mushroom. You may find Shiny underneath."),12,Ink,false,480)];
        const TSharedRef<SWidget> Status=LiveText([this,Id]()
        {
            const auto M=Mushroom(Id);
            if(!M)return FString(TEXT("This mushroom has already been cleared."));
            if(!ViewingHome())return FString(TEXT("Clear mushrooms in your own yard."));
            if(Bool(M,TEXT("picking")))return FString(TEXT("Your worker is clearing this mushroom."));
            const FString Reason=String(M,TEXT("reason"));
            return !Reason.IsEmpty()?Reason:Bool(Shop(),TEXT("canClearMushrooms"))?FString(TEXT("No resource cost.")):String(Shop(),TEXT("clearReason"));
        },11,Muted,false,480);
        Details->AddSlot().AutoHeight().Padding(0,8)[Status];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];
        TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
        Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ClosePopup();})];
        Actions->AddSlot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Clear"),[this,Id]()
        {TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();R->SetStringField(TEXT("id"),Id);Command(TEXT("clearmushroom"),R);},[this,Id]()
        {
            const auto M=Mushroom(Id);
            return ViewingHome()&&!Battle()&&M.IsValid()&&!Bool(M,TEXT("picking"))&&Bool(M,TEXT("canClear"),Bool(Shop(),TEXT("canClearMushrooms")));
        })];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),Scroll);
        return Frame(Body,540,390);
    }
    TSharedRef<SWidget> HUDStatus()
    {
        const TSharedRef<SWidget> Paragraph=LiveText([this](){return StatusText();},11,BYMUI::White,false,700);
        const TSharedRef<SScrollBox> Status=SNew(SScrollBox)+SScrollBox::Slot().Padding(0,0,8,0)[Paragraph];
        const TSharedRef<SVerticalBox> Body=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).MaxDesiredHeight(64)[Status]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)
                [SNew(SBox).Visibility_Lambda([this](){return PC.IsValid()&&(!PC->PlacementMode.IsEmpty()||PC->HasCatapultSelection())?EVisibility::Visible:EVisibility::Collapsed;})
                    [Button(TEXT("Cancel placement"),[this](){if(PC.IsValid())PC->CancelPlacement();})]];
        const TSharedRef<SWidget> Panel=Wood(Body,FMargin(12,8));
        RecordLayoutProbe(TEXT("Status"),Status);RecordLayoutProbe(TEXT("Paragraph"),Paragraph);
        RecordLayoutProbe(TEXT("StatusPanel"),Panel);
        return SNew(SBox).WidthOverride(760)[Panel];
    }
    FString MissionSkinTexture(int32 SurfaceShape,int32 InfernoShape)const
    {
        const bool InfernoSkin=BYMUI::String(Missions(),TEXT("resourceDomain"))==TEXT("inferno");
        return TEXT("source_client/shapes/")+FString::FromInt(InfernoSkin?InfernoShape:SurfaceShape)+TEXT(".png");
    }
    FSlateFontInfo MissionRowFont(bool Bold=false)const
    {
        const TSharedPtr<IPlugin> Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        return Plugin?FSlateFontInfo(FPaths::Combine(Plugin->GetContentDir(),Bold?TEXT("UI/Fonts/VerdanaBold.ttf"):TEXT("UI/Fonts/Verdana.ttf")),11):BYMUI::Font(11);
    }
    TSharedRef<SWidget> MissionRow(const FString& Id,int32 Index,bool Pinned=false)
    {
        using namespace BYMUI;
        const auto Entry=Mission(Id);const FString Icon=String(Entry,TEXT("iconTexture"));
        TSharedRef<SOverlay> Row=SNew(SOverlay);
        Row->AddSlot()[SNew(SImage).Image(ImageBrush(Pinned?MissionSkinTexture(2569,2569)
            :Index%2==0?MissionSkinTexture(1911,97):MissionSkinTexture(2567,2570))).Visibility(EVisibility::HitTestInvisible)];
        Row->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(1,0,0,0)[Image(Icon,38,30)];
        Row->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(42,2,4,0)
            [SNew(SBox).WidthOverride(296).HeightOverride(14).Clipping(EWidgetClipping::ClipToBounds)
                [SNew(STextBlock).Text(FText::FromString(MissionText(Id,TEXT("name")))).Font(MissionRowFont(true))
                    .ColorAndOpacity(FLinearColor(.2f,.2f,.2f)).AutoWrapText(false)]];
        Row->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(42,15.5f,4,0)
            [SNew(SBox).WidthOverride(296).HeightOverride(15).Clipping(EWidgetClipping::ClipToBounds)
                [SNew(STextBlock).Text_Lambda([this,Id,Label=MakeShared<FSnapshotLabel>()]()
                    {
                        if(!Snapshot)return FText::GetEmpty();
                        if(Label->Source.Pin()!=Snapshot)
                        {
                            Label->Source=Snapshot;
                            const FString Value=MissionText(Id,TEXT("description"));
                            Label->Text=FText::FromString(Value.Len()>50?Value.Left(46)+TEXT("..."):Value);
                        }
                        return Label->Text;
                    })
                    .Font(MissionRowFont()).ColorAndOpacity(FLinearColor(.2f,.2f,.2f)).AutoWrapText(false)]];
        Row->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)
            [SNew(SBox).WidthOverride(41).HeightOverride(32).Visibility_Lambda([this,Id]()
                {return Number(Mission(Id),TEXT("state"))==1?EVisibility::HitTestInvisible:EVisibility::Collapsed;})
                [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/2574.png")))]
                    +SOverlay::Slot().Padding(5,4,4,3)[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/134.png")))]]];
        const TSharedRef<SButton> RowButton=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
            .ToolTipText_Lambda([this,Id](){return FText::FromString(MissionText(Id,TEXT("name"))+TEXT("\n")+MissionText(Id,TEXT("description")));})
            .IsEnabled_Lambda([this](){return Idle()&&MissionUIVisible();})
            .OnClicked_Lambda([this,Id](){SelectedMission=Id;ShowPopup(TEXT("MissionInfo"));return FReply::Handled();})
            [SNew(SBox).WidthOverride(340).HeightOverride(32)[Row]];
        RecordLayoutProbe(FName(*(TEXT("MissionRow_")+Id)),RowButton);return RowButton;
    }
    void ToggleMissionDock()
    {
        if(bCompactMissionDock){ShowPopup(TEXT("Missions"));return;}
        MissionWindowState=MissionWindowState==0?1:0;RefreshMissionDock();
    }
    TSharedRef<SWidget> MissionPanel(bool Standalone=false)
    {
        using namespace BYMUI;
        const bool Minimized=!Standalone&&(MissionWindowState==0||bCompactMissionDock);
        const bool Maximized=Standalone||MissionWindowState==2;
        const FString Pinned=PriorityMissionId();
        // Source RebuildContainer gives the unused pinned slot to the list.
        const float DefaultListHeight=Pinned.IsEmpty()?170.f:136.f;
        const auto ListHeight=[this,Standalone,Maximized,DefaultListHeight,Pinned]()
            {return !Maximized?DefaultListHeight:Standalone?340.f:FMath::Max(DefaultListHeight,FMath::Min(432.f,ViewportHeight-463.f)-(Pinned.IsEmpty()?0.f:34.f));};
        const auto PanelHeight=[Minimized,ListHeight,Pinned]()
            {return Minimized?31.f:31.f+ListHeight()+(Pinned.IsEmpty()?0.f:34.f)+7.f;};
        TSharedRef<SVerticalBox> Contents=SNew(SVerticalBox);
        TSharedRef<SHorizontalBox> Header=SNew(SHorizontalBox);
        const TSharedRef<SButton> HeaderButton=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
            .ToolTipText(FText::FromString(TEXT("Open or minimize quests")))
            .OnClicked_Lambda([this,Standalone](){if(Standalone)ClosePopup();else ToggleMissionDock();return FReply::Handled();})
            [LiveText([this](){return MissionLabel(TEXT("title"),TEXT("QUESTS"));},16,White,true)];
        Header->AddSlot().FillWidth(1).VAlign(VAlign_Center).Padding(20,0,0,0)[HeaderButton];RecordLayoutProbe(TEXT("MissionEntry"),HeaderButton);
        const TSharedRef<SWidget> Alert=LiveText([this](){const double Ready=Number(Missions(),TEXT("readyCount"));return Ready>0?Count(Ready):FString();},14,Gold,true);
        Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)[Alert];RecordLayoutProbe(TEXT("MissionAlert"),Alert);
        auto IconButton=[this](const FString& Texture,const FString& Tooltip,TFunction<void()> Action)
        {
            return SNew(SBox).WidthOverride(23).HeightOverride(23)
                [SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(2).IsFocusable(false).ToolTipText(FText::FromString(Tooltip))
                    .OnClicked_Lambda([Action](){Action();return FReply::Handled();})[SNew(SImage).Image(ImageBrush(Texture))]];
        };
        if(!Standalone)Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0)
            [IconButton(MissionSkinTexture(1930,1932),TEXT("Expand quests"),[this]()
                {if(bCompactMissionDock)ShowPopup(TEXT("Missions"));else{MissionWindowState=MissionWindowState==2?1:2;RefreshMissionDock();}})];
        Header->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)
            [IconButton(Minimized?MissionSkinTexture(1936,1940):MissionSkinTexture(1935,1939),Standalone?TEXT("Close"):TEXT("Open or minimize quests"),
                [this,Standalone](){if(Standalone)ClosePopup();else ToggleMissionDock();})];
        Contents->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(31)
            [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(MissionSkinTexture(1926,1928))).Visibility(EVisibility::HitTestInvisible)]
                +SOverlay::Slot()[Header]]];
        if(!Minimized)
        {
            TSharedRef<SScrollBox> List=SNew(SScrollBox).ScrollBarAlwaysVisible(true).ConsumeMouseWheel(EConsumeMouseWheel::Always);
            const auto Entries=MissionMenuEntries();
            for(int32 Index=0;Index<Entries.Num();++Index)
                List->AddSlot().Padding(0,0,0,2)[MissionRow(String(Entries[Index],TEXT("id")),Index)];
            if(Entries.IsEmpty())List->AddSlot().Padding(9,14)[Text(TEXT("All available quests collected."),11,Muted,false,315)];
            RecordLayoutProbe(TEXT("MissionList"),List);
            Contents->AddSlot().AutoHeight().Padding(16,0,4,0)[SNew(SBox).HeightOverride_Lambda([ListHeight](){return FOptionalSize(ListHeight());}).Clipping(EWidgetClipping::ClipToBounds)[List]];
            if(!Pinned.IsEmpty())Contents->AddSlot().AutoHeight().Padding(16,0,16,2)[MissionRow(Pinned,0,true)];
        }
        const TSharedRef<SBorder> Panel=SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor::Transparent).Padding(0)
            .Visibility_Lambda([this](){return MissionUIVisible()?EVisibility::Visible:EVisibility::Collapsed;})
            .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            [SNew(SBox).WidthOverride(380).HeightOverride_Lambda([PanelHeight](){return FOptionalSize(PanelHeight());})
                [SNew(SOverlay)
                    +SOverlay::Slot()[SNew(SImage).Image(ImageBrush(MissionSkinTexture(1919,1921))).Visibility(EVisibility::HitTestInvisible)]
                    +SOverlay::Slot().Padding(15,30,15,5)[SNew(SImage).Image(ImageBrush(MissionSkinTexture(1911,1912))).Visibility(Minimized?EVisibility::Collapsed:EVisibility::HitTestInvisible)]
                    +SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(42).Visibility(Minimized?EVisibility::Collapsed:EVisibility::HitTestInvisible)
                        [SNew(SImage).Image(ImageBrush(MissionSkinTexture(1945,1946)))]]
                    +SOverlay::Slot()[Contents]]];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));RecordLayoutProbe(TEXT("MissionPanel"),Panel);return Panel;
    }
    void RefreshMissionDock()
    {
        if(!MissionDockHost)return;
        MissionDockHost->SetContent(SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[MissionPanel()]);
    }
    TSharedRef<SWidget> MissionPaper(const TSharedRef<SWidget>& Content,float Height=560.f)
    {
        const TSharedRef<SBox> Body=SNew(SBox).WidthOverride(424).HeightOverride(Height-36).Clipping(EWidgetClipping::ClipToBounds)[Content];
        const TSharedRef<SBorder> Panel=SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(18)
            .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})[Body];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Panel)));
        RecordLayoutProbe(TEXT("Body"),Body);RecordLayoutProbe(TEXT("Frame"),Panel);return Panel;
    }
    TSharedRef<SVerticalBox> MissionDialogBody(const FString& Title)
    {
        TSharedRef<SVerticalBox> Body=SNew(SVerticalBox);
        const TSharedRef<SWidget> Heading=Text(Title,18,BYMUI::Ink,true,370);RecordLayoutProbe(TEXT("Title"),Heading);
        Body->AddSlot().AutoHeight().Padding(0,2,0,8)
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [SNew(SBox).MaxDesiredHeight(52).Clipping(EWidgetClipping::ClipToBounds)[Heading]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(4,0,0,0)
                    [SNew(SBox).WidthOverride(27).HeightOverride(27)
                        [SNew(SButton).ButtonStyle(&CloseStyle).ContentPadding(0).IsFocusable(false).ToolTipText(FText::FromString(TEXT("Close")))
                            .OnClicked_Lambda([this](){ClosePopup();return FReply::Handled();})[SNew(SBox)]]]];
        return Body;
    }
    bool InfernoMission(const FString& Id)const
    {return BYMUI::String(Mission(Id),TEXT("resourceDomain"),BYMUI::String(Missions(),TEXT("resourceDomain")))==TEXT("inferno");}
    FString MissionResourceName(const FString& Id,int32 Index)const
    {
        const TCHAR* Surface[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo"),TEXT("Shiny")};
        const TCHAR* InfernoNames[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma"),TEXT("Shiny")};
        return Index>=0&&Index<5?FString(InfernoMission(Id)?InfernoNames[Index]:Surface[Index]):FString();
    }
    FString MissionRewardTexture(const FString& Id,int32 Index)const
    {
        if(Index<0||Index>=5)return FString();
        const TCHAR* Surface[]={TEXT("2026"),TEXT("2029"),TEXT("2030"),TEXT("2031"),TEXT("2032")};
        const TCHAR* InfernoShapes[]={TEXT("2035"),TEXT("2036"),TEXT("2037"),TEXT("2038"),TEXT("2032")};
        return TEXT("source_client/shapes/")+FString(InfernoMission(Id)?InfernoShapes[Index]:Surface[Index])+TEXT(".png");
    }
#include "BYMHUDChaosMissions.inl"
    TSharedRef<SWidget> MissionRewards(const FString& Id)
    {
        using namespace BYMUI;const auto Entry=Mission(Id);
        if(!MissionWeaponType(Id).IsEmpty())return MissionWeaponRewards(Id);
        const FString Monster=String(Entry,TEXT("monsterType"));
        if(!Monster.IsEmpty())
        {
            const auto Definition=MonsterDefinition(Monster);
            return SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)[Image(String(Definition,TEXT("portraitTexture"),String(Definition,TEXT("menuTexture"))),68,68)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [LiveText([this,Id,Monster](){return Count(Number(Mission(Id),TEXT("nominalMonsters")))+TEXT(" × ")+MonsterName(Monster);},14,Ink,true,320)];
        }
        const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo"),TEXT("shiny")};

        TSharedRef<SHorizontalBox> Rewards=SNew(SHorizontalBox);
        for(int32 Index=0;Index<5;++Index)
        {
            const FString Key=Keys[Index],Name=MissionResourceName(Id,Index);
            Rewards->AddSlot().FillWidth(1).HAlign(HAlign_Center)
                [SNew(SBox).WidthOverride(79).HeightOverride(52)
                    [SNew(SOverlay)+SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[Image(MissionRewardTexture(Id,Index),59,45)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,10,0,0)[Text(Name,9,Ink,false)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0,27,0,0)
                            [SNew(SBox).WidthOverride(52).HeightOverride(15)
                                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                                    [LiveText([this,Id,Key](){return Count(Number(Object(Mission(Id),TEXT("rewards")),*Key));},10,Ink,true)]]]]];
        }
        return Rewards;
    }
    bool MissionClaimQuoteCurrent()const
    {
        const auto Current=Mission(SelectedMission);
        return MissionUIVisible()&&BYMUI::Bool(Current,TEXT("canClaim"))&&BYMUI::Bool(Current,TEXT("requiresPartial"))
            &&!ConfirmedMissionToken.IsEmpty()&&BYMUI::String(Current,TEXT("token"))==ConfirmedMissionToken
            &&BYMUI::String(Current,TEXT("yardId"))==BYMUI::String(MissionClaimQuote,TEXT("yardId"));
    }
    void CollectMission()
    {
        using namespace BYMUI;const auto Entry=Mission(SelectedMission);
        if(!MissionUIVisible()||!Bool(Entry,TEXT("canClaim")))return;
        if(Bool(Entry,TEXT("requiresPartial")))
        {ConfirmedMissionToken=String(Entry,TEXT("token"));MissionClaimQuote=Entry;ShowPopup(TEXT("MissionClaim"));return;}
        const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("id"),SelectedMission);
        if(!String(Entry,TEXT("yardId")).IsEmpty())Request->SetStringField(TEXT("yard"),String(Entry,TEXT("yardId")));
        Request->SetStringField(TEXT("token"),String(Entry,TEXT("token")));Request->SetBoolField(TEXT("acceptPartial"),false);Command(TEXT("missionClaim"),Request);
    }
    void ConfirmMissionClaim()
    {
        if(!MissionClaimQuoteCurrent())return;
        const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("id"),SelectedMission);
        if(!BYMUI::String(MissionClaimQuote,TEXT("yardId")).IsEmpty())Request->SetStringField(TEXT("yard"),BYMUI::String(MissionClaimQuote,TEXT("yardId")));
        Request->SetStringField(TEXT("token"),ConfirmedMissionToken);Request->SetBoolField(TEXT("acceptPartial"),true);Command(TEXT("missionClaim"),Request);
    }
    void FindMissionTribe(const FString& Id)
    {
        const auto Entry=Mission(Id);
        if(!Idle()||!MissionUIVisible()||!PC.IsValid()||!Entry||!Entry->HasField(TEXT("tribeIndex"))||BYMUI::Number(Entry,TEXT("state"))!=0)return;
        SeenTribeTarget=PC->TribeTargetRevision;
        if(PC->FindTribeTarget(static_cast<int32>(BYMUI::Number(Entry,TEXT("tribeIndex")))))PendingTribeMission=Id;
    }
    void ReceiveTribeTarget()
    {
        if(!PC.IsValid()||SeenTribeTarget==PC->TribeTargetRevision)return;
        SeenTribeTarget=PC->TribeTargetRevision;
        const FString RequestedMission=PendingTribeMission;PendingTribeMission.Empty();
        if(RequestedMission.IsEmpty()||Popup!=TEXT("MissionInfo")||SelectedMission!=RequestedMission||!ViewingHome()||Battle())return;
        const auto Result=BYMUI::Object(BYMUI::Parse(PC->LastTribeTargetMap),TEXT("map"));
        const auto Search=BYMUI::Object(Result,TEXT("tribeSearch"));
        const auto Target=BYMUI::Object(Result,TEXT("selected"));
        if(!BYMUI::Bool(Search,TEXT("found"))||!Target||BYMUI::Number(Search,TEXT("tribeIndex"),-1)!=BYMUI::Number(Mission(RequestedMission),TEXT("tribeIndex"),-2))return;
        WorldMap=Result;MapOwnedPage=0;FocusMapCell(Target);ShowPopup(TEXT("MapRoom"));
    }
    FString MissionObjectiveClarification(const FString& Id)const
    {
        // INFERNO_QUESTS IUC5 retains its authored title/reward, but its actual
        // rule is IC5 (Balthazar). Explain that original mismatch to the player.
        return Id==TEXT("IUC5")&&InfernoMission(Id)?FString(TEXT("Requirement: unlock Balthazar. Reward: 2 Valgos.")):FString();
    }
    TSharedRef<SWidget> MissionInfoDialog()
    {
        using namespace BYMUI;const FString Id=SelectedMission;const auto Entry=Mission(Id);
        TSharedRef<SVerticalBox> Body=MissionDialogBody(MissionText(Id,TEXT("name")));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(String(Entry,TEXT("imageTexture")),196,150)];
        const TSharedRef<SWidget> Description=LiveText([this,Id]()
            {return (Number(Mission(Id),TEXT("state"))==1?MissionLabel(TEXT("completed"),TEXT("Completed: Click \"Collect\""))+TEXT("\n"):FString())+MissionText(Id,TEXT("description"));},12,Ink,false,400);
        Details->AddSlot().AutoHeight().Padding(5,8)[Description];RecordLayoutProbe(TEXT("MissionDescription"),Description);
        const auto Clarification=LiveText([this,Id](){return MissionObjectiveClarification(Id);},12,Ink,true,400);
        Details->AddSlot().AutoHeight().Padding(5,3)[SNew(SBox).Visibility_Lambda([this,Id](){return MissionObjectiveClarification(Id).IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})[Clarification]];
        RecordLayoutProbe(TEXT("MissionObjectiveClarification"),Clarification);
        const TSharedRef<SWidget> Hint=LiveText([this,Id]()
            {const FString Value=MissionText(Id,TEXT("hint"));return Number(Mission(Id),TEXT("state"))==1||Value.IsEmpty()?FString():MissionLabel(TEXT("hint"),TEXT("Hint:"))+TEXT(" ")+Value;},11,Muted,false,400);
        Details->AddSlot().AutoHeight().Padding(5,3)[Hint];RecordLayoutProbe(TEXT("MissionHint"),Hint);
        if(Entry&&Entry->HasField(TEXT("tribeIndex"))&&Number(Entry,TEXT("state"))==0)
        {
            const auto Find=Button(TEXT("Find tribe on map"),[this,Id](){FindMissionTribe(Id);},[this](){return MissionUIVisible();});
            Details->AddSlot().AutoHeight().Padding(5,8)[Find];RecordLayoutProbe(TEXT("MissionFindTribe"),Find);
            Details->AddSlot().AutoHeight().Padding(5,2)[Text(TEXT("Scout a wild outpost, then destroy its Town Hall. Destroying the Town Hall completes this quest; destroying the outpost requires 90% damage."),11,Muted,false,400)];
            Details->AddSlot().AutoHeight().Padding(5,2)[LiveText([this](){return PC.IsValid()&&PC->PendingOperation==TEXT("mapFindTribe")?FString(TEXT("Finding a tribe outpost…")):StatusText();},11,Red,false,400)];
        }
        AddMissionWeaponDetails(Id,Details);
        TSharedRef<SScrollBox> Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("MissionContent"),Scroll);
        Body->AddSlot().AutoHeight().Padding(5,6)[Text(MissionLabel(TEXT("reward"),TEXT("Reward:")),11,Ink,true)];
        const TSharedRef<SWidget> Rewards=MissionRewards(Id);Body->AddSlot().AutoHeight()[Rewards];RecordLayoutProbe(TEXT("MissionRewards"),Rewards);
        Body->AddSlot().AutoHeight().Padding(5,3)[LiveText([this,Id](){return Count(Number(Mission(Id),TEXT("xp")))+(InfernoMission(Id)?TEXT(" Inferno XP"):TEXT(" XP"));},11,Muted)];
        const TSharedRef<SWidget> Status=LiveText([this,Id](){return String(Mission(Id),TEXT("reason"));},11,Red,false,400);
        Body->AddSlot().AutoHeight().Padding(5,3)[SNew(SBox).MaxDesiredHeight(38)[Status]];RecordLayoutProbe(TEXT("Status"),Status);
        const TSharedRef<SWidget> Collect=Button(MissionLabel(TEXT("collect"),TEXT("Collect")),[this](){CollectMission();},
            [this,Id](){return MissionUIVisible()&&Bool(Mission(Id),TEXT("canClaim"));});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Back"),[this](){ShowPopup(TEXT("Missions"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Collect];
        Body->AddSlot().AutoHeight().Padding(0,6,0,0)[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("MissionCollect"),Collect);
        return MissionPaper(Body);
    }
    TSharedRef<SWidget> MissionClaimDialog()
    {
        using namespace BYMUI;const auto Quote=MissionClaimQuote;
        const FString Monster=String(Quote,TEXT("monsterType"));const double Accepted=Number(Quote,TEXT("acceptedMonsters")),Lost=Number(Quote,TEXT("lostMonsters"));
        const bool InfernoReward=String(Quote,TEXT("resourceDomain"))==TEXT("inferno");
        TSharedRef<SVerticalBox> Body=MissionDialogBody(InfernoReward?TEXT("Inferno Compound space"):TEXT("Housing space"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        FString Warning=Accepted>0?MissionLabel(TEXT("partialHousing"),TEXT("You only have enough space in Housing for #v1# of the monsters in this Quest reward. Do you wish to continue?"))
            :MissionLabel(TEXT("noHousing"),TEXT("You do not have enough space in Housing for any of the monsters in this Quest reward. Do you wish to continue?"));
        Warning.ReplaceInline(TEXT("#v1#"),*Count(Accepted));
        if(InfernoReward)Warning.ReplaceInline(TEXT("Housing"),TEXT("your Inferno Compound"));
        Details->AddSlot().AutoHeight().Padding(5,8)[Text(Warning,12,Ink,false,400)];
        const TSharedRef<SWidget> Loss=Text(TEXT("Receive: ")+Count(Accepted)+TEXT(" × ")+MonsterName(Monster)+TEXT("\nPermanently lose: ")+Count(Lost)
            +TEXT(" × ")+MonsterName(Monster)+TEXT("\nThis quest will be marked collected and cannot be collected again."),13,Red,false,400);
        Details->AddSlot().AutoHeight().Padding(5,9)[Loss];RecordLayoutProbe(TEXT("MissionLoss"),Loss);
        Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("The full reward still grants ")+Count(Number(Quote,TEXT("xp")))+(InfernoReward?TEXT(" Inferno XP. Go back to make space in your Inferno Compound before collecting."):TEXT(" XP. Go back to make space in Housing before collecting.")),11,Muted,false,400)];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("MissionContent"),Scroll);
        const TSharedRef<SWidget> Status=LiveText([this](){return MissionClaimQuoteCurrent()?FString():TEXT("The reward, yard or available monster space changed. Go back and review the current reward.");},11,Red,false,400);
        Body->AddSlot().AutoHeight().Padding(5,7)[SNew(SBox).MaxDesiredHeight(42)[Status]];RecordLayoutProbe(TEXT("Status"),Status);
        const TSharedRef<SWidget> Confirm=Button(MissionLabel(TEXT("collect"),TEXT("Collect")),[this](){ConfirmMissionClaim();},[this](){return MissionClaimQuoteCurrent();});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowPopup(TEXT("MissionInfo"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("MissionCollect"),Confirm);return MissionPaper(Body,480);
    }
    void BuildGame()
    {
        using namespace BYMUI;
        TSharedRef<SHorizontalBox> Dock=SNew(SHorizontalBox);
        Dock->AddSlot().AutoWidth().Padding(0,0,3,0)[Button(TEXT("Buildings"),[this](){ShowPopup(TEXT("Construction"));},[this](){return ViewingOwnYard()&&!Battle();})];
        Dock->AddSlot().AutoWidth().Padding(0,0,3,0)[Button(TEXT("Monsters"),[this](){ShowArmy(0);},[this](){return ViewingOwnYard()&&!Battle();})];
        Dock->AddSlot().AutoWidth().Padding(0,0,3,0)[Button(TEXT("Map Room"),[this](){OpenMapRoom();},[this](){return !Battle();})];
        Dock->AddSlot().AutoWidth()[Button(TEXT("Rankings"),[this](){ShowPopup(TEXT("Rivals"));},[this](){return !Battle();})];
        RecordLayoutProbe(TEXT("Actions"),Dock);
        TSharedRef<SHorizontalBox> Utility=SNew(SHorizontalBox);
        Utility->AddSlot().AutoWidth().Padding(0,0,4,0)
            [SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).IsEnabled_Lambda([this](){return Idle();}).OnClicked_Lambda([this](){if(PC.IsValid())PC->ReturnHome();return FReply::Handled();})
                [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(IsAttacking()?TEXT("End attack"):TEXT("Home"));}).Font(ButtonFont()).ColorAndOpacity(White)]];
        Utility->AddSlot().AutoWidth().Padding(0,0,4,0)[Button(TEXT("Collect"),[this](){Command(TEXT("collect"),MakeShared<FJsonObject>());},[this](){return ViewingOwnYard()&&!Battle();})];
        Utility->AddSlot().AutoWidth()[Button(TEXT("Menu"),[this](){ShowPopup(TEXT("Menu"));})];
        ChildSlot[SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(8,6,0,0)
                [SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(237.f,ViewportWidth*.44f));})
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[ResourceHUD()]]]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,10,12,0)[SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(235.f,ViewportWidth*.44f));})
                    .HeightOverride_Lambda([this](){return FOptionalSize(FMath::Max(1.f,ViewportHeight-90.f));})
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Right).VAlign(VAlign_Top)[SNew(SBox).WidthOverride(235)
                        [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[BattleHeader()]
                            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,6,0,0)[ShinyHUD()]
                            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0,12,0,0)[WorkerHUD()]]]]]
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(8,244,0,145)[SAssignNew(DeploymentHost,SBox).WidthOverride(210)]
            +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(10,0,0,11)
                [SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(260.f,ViewportWidth*.36f));}).HeightOverride(54)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Wood(Utility,FMargin(10,9))]]]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,10,11)
                [SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(470.f,ViewportWidth*.56f));}).HeightOverride(54)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Wood(Dock,FMargin(10,9))]]]
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(16,0,16,74)
                [SNew(SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Clamp(ViewportWidth-32.f,1.f,760.f));})
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[HUDStatus()]]]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0,0,10,112)
                [SAssignNew(MissionDockHost,SBox).WidthOverride_Lambda([this](){return FOptionalSize(FMath::Min(380.f,ViewportWidth*.56f));})
                    .Visibility_Lambda([this](){return MissionUIVisible()?EVisibility::Visible:EVisibility::Collapsed;})
                    [SNew(SBox)]]
            +SOverlay::Slot().Padding(24,34,24,130)
                [SAssignNew(PopupHost,SBox).Visibility(EVisibility::Collapsed)]
            +SOverlay::Slot()[SAssignNew(PlanetHost,SBox).Visibility(EVisibility::Collapsed)]];
        RecordLayoutProbe(TEXT("MissionDock"),MissionDockHost.ToSharedRef());
        SeenStructure.Empty();SeenMissionStructure.Empty();SeenDeployment.Empty();RefreshDeployment();RefreshMissionDock();RefreshPopup();
    }
    void RefreshPopup()
    {
        if(!PopupHost)return;
        if(PlanetHost&&(Popup==TEXT("MapRoom")||(PlanetScreen&&IsPlanetConfirmation())))
        {
            PopupHost->SetContent(SNullWidget::NullWidget);PopupHost->SetVisibility(EVisibility::Collapsed);
            RefreshPlanetScreen();
            return;
        }
        if(PlanetScreen)
        {
            if(PlanetHost){PlanetHost->SetContent(SNullWidget::NullWidget);PlanetHost->SetVisibility(EVisibility::Collapsed);}
            PlanetScreen.Reset();PlanetModal.Reset();MapCanvas.Reset();MapJumpX.Reset();MapJumpY.Reset();
            MapPlaces.Reset();MapDetails.Reset();CellSummary.Reset();SummarySource.Reset();SummaryCellId.Empty();
            PlanetNotice.Empty();
        }
        if(Popup.IsEmpty()){PopupHost->SetContent(SNullWidget::NullWidget);PopupHost->SetVisibility(EVisibility::Collapsed);return;}
        TSharedRef<SWidget> Content=SNew(SBox);
        if(Popup==TEXT("ServerAdmin"))Content=AdminDialog();
        else if(Popup==TEXT("Construction"))Content=Construction();
        else if(Popup==TEXT("Blueprint"))Content=BlueprintDialog();
        else if(Popup==TEXT("Army"))Content=ArmyDialog();
        else if(Popup==TEXT("Catapult"))Content=CatapultDialog();
        else if(Popup==TEXT("MonsterLab"))Content=MonsterLabDialog();
        else if(Popup==TEXT("LabConfirm"))Content=LabConfirmationDialog();
        else if(Popup==TEXT("Chaos"))Content=ChaosDialog();
        else if(Popup==TEXT("ChaosConfirm"))Content=ChaosConfirmationDialog();
        else if(Popup==TEXT("Events"))Content=CarnageDialog();
        else if(Popup==TEXT("EventsAttack"))Content=CarnageAttackDialog();
        else if(Popup==TEXT("InfernoMap"))Content=InfernoMapDialog();
        else if(Popup==TEXT("InfernoMapAttack"))Content=InfernoMapAttackDialog();
        else if(Popup==TEXT("Inferno"))Content=InfernoDialog();
        else if(Popup==TEXT("InfernoEmerge")||Popup==TEXT("InfernoAttack"))Content=InfernoConfirmationDialog();
        else if(Popup==TEXT("Champions"))Content=ChampionDialog();
        else if(Popup==TEXT("ChampionConfirm")||Popup==TEXT("ChampionRename"))Content=ChampionConfirmationDialog();
        else if(Popup==TEXT("Missions"))Content=MissionPanel(true);
        else if(Popup==TEXT("MissionInfo"))Content=MissionInfoDialog();
        else if(Popup==TEXT("MissionClaim"))Content=MissionClaimDialog();
        else if(Popup==TEXT("HatcheryControl"))Content=HCCDialog();
        else if(Popup==TEXT("FinishHCC"))Content=HCCFinishDialog();
        else if(Popup==TEXT("Juicer"))Content=JuicerDialog();
        else if(Popup==TEXT("ConfirmJuice"))Content=JuiceConfirmationDialog();
        else if(Popup==TEXT("Rivals"))Content=RivalsDialog();
        else if(Popup==TEXT("YardPlanner"))Content=PlannerDialog();
        else if(Popup==TEXT("MapAttack")||Popup==TEXT("MapAbandon")||Popup==TEXT("MapRelocate"))Content=MapConfirmationDialog();
        else if(Popup==TEXT("Building"))Content=BuildingDialog();
        else if(Popup==TEXT("CancelBuilding"))Content=CancelBuildingDialog();
        else if(Popup==TEXT("RecycleTrap"))Content=RecycleTrapDialog();
        else if(Popup==TEXT("RecycleBuilding"))Content=RecycleBuildingDialog();
        else if(Popup==TEXT("Bunker"))Content=BunkerDialog();
        else if(Popup==TEXT("DismissBunker"))Content=DismissBunkerDialog();
        else if(Popup==TEXT("Store"))Content=StoreDialog();
        else if(Popup==TEXT("StoreConfirm"))Content=StoreConfirmationDialog();
        else if(Popup==TEXT("ProtectionConfirm"))Content=ProtectionConfirmationDialog();
        else if(Popup==TEXT("Mushroom"))Content=MushroomDialog();
        else if(Popup==TEXT("BattleResult"))Content=BattleResultDialog();
        else Content=MenuDialog();
        PopupHost->SetContent(SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).Visibility(EVisibility::SelfHitTestInvisible)[Content]);
        PopupHost->SetVisibility(EVisibility::SelfHitTestInvisible);
        if(Popup==TEXT("ChampionRename")&&ChampionRenameInput&&PC.IsValid()&&FSlateApplication::IsInitialized())
            FSlateApplication::Get().SetKeyboardFocus(ChampionRenameInput,EFocusCause::SetDirectly);
        if(Popup==TEXT("InfernoMap")&&InfernoMapCanvas&&PC.IsValid()&&FSlateApplication::IsInitialized())
            FSlateApplication::Get().SetUserFocus(PC->GetLocalPlayer()?PC->GetLocalPlayer()->GetControllerId():0,InfernoMapCanvas.ToSharedRef(),EFocusCause::SetDirectly);
        if(Popup==TEXT("YardPlanner")&&PlannerCanvas&&PC.IsValid()&&FSlateApplication::IsInitialized())
            FSlateApplication::Get().SetKeyboardFocus(PlannerCanvas,EFocusCause::SetDirectly);
    }
    void SelectBuildingBlueprint(int32 Type)
    {
        if(!Definition(Type))return;
        Blueprint=Type;Popup=TEXT("Blueprint");bRefreshPopup=true;
    }
    bool CanBeginBuildingPlacement(int32 Type)const
    {
        return PC.IsValid()&&ViewingOwnYard()&&!Battle()&&Definition(Type).IsValid()
            &&BYMUI::Bool(BuildOption(Type),TEXT("canBuild"));
    }
    void BeginBuildingPlacement(int32 Type)
    {
        if(!CanBeginBuildingPlacement(Type))return;
        PC->SelectedBuildingType=Type;PC->PlacementMode=TEXT("build");
        PC->StatusMessage=TEXT("Choose an empty location for ")+BYMUI::String(Definition(Type),TEXT("name"))
            +TEXT(". Green footprint means the position is clear. Escape cancels.");
        ClosePopup();
    }
    FString RailgunRulesText(const TSharedPtr<FJsonObject>& Railgun)const
    {
        if(!Railgun)return FString();
        return TEXT("Locks onto visible ground monsters within its target range. The piercing beam continues past its target and through buildings, hitting ground monsters along the line, including hidden monsters caught in its path. It cannot hit flying monsters. Damage decreases as the tower loses health.");
    }
    FString RailgunStatsText(const TSharedPtr<FJsonObject>& Railgun)const
    {
        using namespace BYMUI;if(!Railgun)return FString();
        return TEXT("Base damage per ground monster: ")+Count(Number(Railgun,TEXT("baseDamage")))+TEXT(" at full health")
            +TEXT("\nDamage at current health: ")+Count(Number(Railgun,TEXT("healthScaledDamage")))
            +TEXT("\nTarget range: ")+Count(Number(Railgun,TEXT("acquisitionRangePixels")))
            +TEXT("   Piercing beam length: ")+Count(Number(Railgun,TEXT("beamLengthPixels")))
            +FString::Printf(TEXT("\nShot interval: %.2f seconds"),Number(Railgun,TEXT("attackIntervalSeconds")));
    }
    FString RailgunUpgradeText(const FString& Id)const
    {
        using namespace BYMUI;const auto Next=Object(Building(Id),TEXT("nextRailgun"));if(!Next)return FString();
        return TEXT("Next level: ")+Count(Number(Next,TEXT("baseDamage")))+TEXT(" damage per ground monster at full health")
            +TEXT("   Target range: ")+Count(Number(Next,TEXT("acquisitionRangePixels")));
    }
    bool CanUpgradeBuilding(const FString& Id)const
    {
        return Idle()&&ViewingOwnYard()&&!Battle()&&BYMUI::Bool(Building(Id),TEXT("canUpgrade"));
    }
    void BeginBuildingUpgrade(const FString& Id)
    {
        if(CanUpgradeBuilding(Id))BuildingCommand(TEXT("upgrade"),Id);
    }
    FString TrapRulesText(const TSharedPtr<FJsonObject>& Trap)const
    {
        using namespace BYMUI;if(!Trap)return FString();
        const FString Trigger=Bool(Trap,TEXT("heavyOnly"))
            ?FString(TEXT("Triggered by Crabatron, Project X or D.A.V.E. on the ground."))
            :FString(TEXT("Triggered by ground attackers."));
        const FString Targets=Number(Trap,TEXT("airDamageScale"))>0
            ?TEXT("Hits nearby ground monsters and deals ")+Count(Number(Trap,TEXT("airDamageScale"))*100.)+TEXT("% damage to flying monsters.")
            :FString(TEXT("Damages nearby ground monsters only."));
        return Trigger+TEXT("\n")+Count(Number(Trap,TEXT("damage")))+TEXT(" damage at the centre, falling to half at the blast edge. ")
            +Targets+TEXT("\nHidden from visitors and attackers. Single use: build a new trap after it explodes.");
    }
    FString TrapStatusText(const FString& Id)const
    {
        const auto Trap=BYMUI::Object(Building(Id),TEXT("trap"));
        if(!Trap)return FString();
        return BYMUI::String(Trap,TEXT("state"))==TEXT("armed")
            ?FString(TEXT("Armed - concealed from visitors and attackers."))
            :FString(TEXT("Under construction - arms when the worker finishes."));
    }
    #include "BYMHUDBuildingRecycle.inl"
    void BeginTrapRecycling(const FString& Id)
    {
        using namespace BYMUI;const auto Trap=Object(Building(Id),TEXT("trap")),Refund=Object(Trap,TEXT("recycleRefund"));
        if(!ViewingHome()||Battle()||!Bool(Trap,TEXT("canRecycle"))||!Refund)return;
        RecycleTrapId=Id;RecycleTrapQuote=MakeShared<FJsonObject>();
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
            RecycleTrapQuote->SetNumberField(Resource,Number(Refund,Resource));
        ShowPopup(TEXT("RecycleTrap"));
    }
    bool TrapRecycleQuoteCurrent()const
    {
        using namespace BYMUI;const auto Trap=Object(Building(RecycleTrapId),TEXT("trap")),Refund=Object(Trap,TEXT("recycleRefund"));
        if(!ViewingHome()||Battle()||!RecycleTrapQuote||!Refund||!Bool(Trap,TEXT("canRecycle")))return false;
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
            if(Number(Refund,Resource)!=Number(RecycleTrapQuote,Resource))return false;
        return true;
    }
    FString TrapRecycleRefundText()const
    {
        using namespace BYMUI;
        if(!TrapRecycleQuoteCurrent())return TEXT("The trap or available storage has changed. Go back and open Recycle trap again to review the current refund.");
        const auto Trap=Object(Building(RecycleTrapId),TEXT("trap"));
        double Total=0;for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Total+=Number(RecycleTrapQuote,Resource);
        FString Result=TEXT("You receive: ")+(Total>0?Cost(RecycleTrapQuote):FString(TEXT("0 resources")))+TEXT(". Recycling returns up to 50% of the original construction cost.");
        if(Bool(Trap,TEXT("recycleOverflow")))Result+=TEXT("\nYour storage has insufficient room. The excess refund will be lost.");
        return Result;
    }
    void ConfirmTrapRecycling()
    {
        if(!PC.IsValid()||!Idle()||!TrapRecycleQuoteCurrent())return;
        const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),RecycleTrapId);
        Request->SetObjectField(TEXT("expectedRefund"),RecycleTrapQuote);
        if(PC->SendCommand(TEXT("recycleTrap"),BYMUI::Json(Request)))ShowPopup(TEXT("Building"));
    }
    TSharedRef<SWidget> RecycleTrapDialog()
    {
        using namespace BYMUI;const auto Body=DialogBody(TEXT("Recycle trap?"));const auto Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("This removes your completed trap. A trap consumed in an explosion gives no refund."),12,Ink,false,492)];
        const auto Refund=LiveText([this](){return TrapRecycleRefundText();},12,Ink,true,492);
        Details->AddSlot().AutoHeight().Padding(4,10)[Refund];RecordLayoutProbe(TEXT("TrapRecycleRefund"),Refund);
        const auto Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];Body->AddSlot().FillHeight(1)[Scroll];
        const auto Confirm=Button(TEXT("Recycle trap"),[this](){ConfirmTrapRecycling();},[this](){return Idle()&&TrapRecycleQuoteCurrent();});
        const auto Back=Button(TEXT("Go back"),[this](){ShowPopup(TEXT("Building"));});
        const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Back]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];Body->AddSlot().AutoHeight().Padding(0,10)[Actions];
        RecordLayoutProbe(TEXT("TrapRecycleScroll"),Scroll);RecordLayoutProbe(TEXT("TrapRecycleActions"),Actions);
        RecordLayoutProbe(TEXT("TrapRecycleConfirm"),Confirm);RecordLayoutProbe(TEXT("TrapRecycleBack"),Back);
        return Frame(Body,560,390);
    }
    TSharedRef<SWidget> Construction()
    {
        using namespace BYMUI;
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Buildings"));TSharedRef<SHorizontalBox> Tabs=SNew(SHorizontalBox);
        const TCHAR* Names[]={TEXT("Resources"),TEXT("Buildings"),TEXT("Defensive"),TEXT("Decorations")};
        for(int32 I=0;I<4;++I)
        {
            const int32 Group=I+1;
            Tabs->AddSlot().FillWidth(1).Padding(2,0)[Button((BuildGroup==Group?TEXT("[ "):TEXT(""))+FString(Names[I])+(BuildGroup==Group?TEXT(" ]"):TEXT("")),[this,Group](){BuildGroup=Group;BuildPage=0;bRefreshPopup=true;})];
        }
        Body->AddSlot().AutoHeight().Padding(0,0,0,12)[Tabs];
        const TCHAR* DecorationCategories[]={TEXT("War"),TEXT("Nature"),TEXT("Leisure"),TEXT("Flags"),TEXT("Special")};
        if(BuildGroup==4)
        {
            // BUILDINGSPOPUP.SwitchB retains these five original subgroups.
            TSharedRef<SHorizontalBox> Subcategories=SNew(SHorizontalBox);
            for(int32 Index=0;Index<5;++Index)
                Subcategories->AddSlot().FillWidth(1).Padding(2,0)[Button((DecorationCategory==Index?TEXT("[ "):TEXT(""))+FString(DecorationCategories[Index])+(DecorationCategory==Index?TEXT(" ]"):TEXT("")),
                    [this,Index](){DecorationCategory=Index;BuildPage=0;bRefreshPopup=true;})];
            Body->AddSlot().AutoHeight().Padding(0,0,0,10)[Subcategories];
        }
        TArray<TSharedPtr<FJsonObject>> Entries;
        for(const auto& V:Array(Object(Snapshot,TEXT("catalog")),TEXT("buildings")))
        {
            const auto B=V->AsObject();if(Number(B,TEXT("group"))!=BuildGroup)continue;
            if(BuildGroup==4)
            {
                const auto Offer=Decoration(static_cast<int32>(Number(B,TEXT("id"))));
                if(!Offer||String(Offer,TEXT("category"))!=DecorationCategories[DecorationCategory])continue;
            }
            Entries.Add(B);
        }
        BuildPage=FMath::Clamp(BuildPage,0,FMath::Max(0,(Entries.Num()-1)/10));
        TSharedRef<SUniformGridPanel> Grid=SNew(SUniformGridPanel).SlotPadding(FMargin(5));
        for(int32 I=BuildPage*10;I<FMath::Min(Entries.Num(),BuildPage*10+10);++I)
        {
            const auto B=Entries[I];const int32 Type=Number(B,TEXT("id"));
            const FString MenuArt=String(B,TEXT("menuTexture"),String(B,TEXT("thumbnailTexture"),String(B,TEXT("texture"))));
            TSharedRef<SOverlay> Card=SNew(SOverlay);
            const FVector2D ArtSize=SourceImageSize(MenuArt);
            const TSharedRef<SImage> CardImage=SNew(SImage).Image(ImageBrush(MenuArt)).Visibility(EVisibility::HitTestInvisible);
            // Source menu cards are 120x160. Preserve the actual image's aspect
            // even before its imported texture is ready or on a sparse page.
            Card->AddSlot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                .HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::HitTestInvisible)
                [SNew(SBox).WidthOverride(static_cast<float>(ArtSize.X)).HeightOverride(static_cast<float>(ArtSize.Y))[CardImage]]];
            Card->AddSlot().VAlign(VAlign_Top).Padding(3,5,3,0)[Text(String(B,TEXT("name")),11,Ink,false,114)];
            Card->AddSlot().VAlign(VAlign_Bottom).Padding(3,0,3,7)
                [SNew(STextBlock).Text_Lambda([this,Type]()
                    {
                        const auto D=Decoration(Type),O=D?D:BuildOption(Type);
                        return FText::FromString(D?Count(Number(D,TEXT("price")))+TEXT(" Shiny")
                            :Count(Number(O,TEXT("owned")))+TEXT(" / ")+Count(Number(O,TEXT("limit"))));
                    }).Font(Font(11)).ColorAndOpacity_Lambda([this,Type]()
                    {
                        const auto D=Decoration(Type),O=D?D:BuildOption(Type);
                        if(D)return Bool(D,TEXT("canBuy"))?Ink:Red;
                        return Number(O,TEXT("owned"))>=Number(O,TEXT("limit"))?Red:Ink;
                    })];
            const TSharedRef<SButton> CardButton=SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(0).IsFocusable(false)
                .ToolTipText_Lambda([this,Type](){const auto D=Decoration(Type);return FText::FromString(String(D?D:BuildOption(Type),TEXT("reason"),TEXT("View building details")));})
                .OnClicked_Lambda([this,Type](){SelectBuildingBlueprint(Type);return FReply::Handled();})[Card];
            Grid->AddSlot((I%10)%5,(I%10)/5).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [SNew(SBox).WidthOverride(120).HeightOverride(160)[CardButton]];
            RecordLayoutProbe(FName(*FString::Printf(TEXT("BuildCard%d"),Type)),CardButton);
            RecordLayoutProbe(FName(*FString::Printf(TEXT("BuildArt%d"),Type)),CardImage);
        }
        // SUniformGridPanel infers its dimensions from occupied slots. Reserve
        // all ten source positions so one remaining card cannot fill the page.
        // These empty layout boxes have no drawing or pointer/focus handlers.
        for(int32 Slot=FMath::Min(10,Entries.Num()-BuildPage*10);Slot<10;++Slot)
            Grid->AddSlot(Slot%5,Slot/5).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [SNew(SBox).WidthOverride(120).HeightOverride(160).Visibility(EVisibility::HitTestInvisible)];
        const TSharedRef<SScaleBox> GridViewport=SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            .HAlign(HAlign_Center).VAlign(VAlign_Top)
            [SNew(SBox).WidthOverride(650).HeightOverride(340)[Grid]];
        Body->AddSlot().FillHeight(1)[GridViewport];
        RecordLayoutProbe(TEXT("BuildGrid"),Grid);RecordLayoutProbe(TEXT("BuildGridViewport"),GridViewport);
        if(!Entries.Num())Body->AddSlot().AutoHeight().Padding(0,10)[Text(TEXT("No buildings available in this category."),12,Muted)];
        const TSharedRef<SHorizontalBox> Pager=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Previous"),[this](){--BuildPage;bRefreshPopup=true;},[this](){return BuildPage>0;})]
                +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(FString::Printf(TEXT("Page %d / %d"),BuildPage+1,FMath::Max(1,FMath::DivideAndRoundUp(Entries.Num(),10))),11)]
                +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Next"),[this](){++BuildPage;bRefreshPopup=true;},[this,Entries](){return (BuildPage+1)*10<Entries.Num();})];
        Body->AddSlot().AutoHeight().Padding(0,8,0,0)[Pager];RecordLayoutProbe(TEXT("BuildPager"),Pager);
        return Frame(Body,762,BuildGroup==4?574:522);
    }
    TSharedRef<SWidget> BlueprintDialog()
    {
        using namespace BYMUI;const auto B=Definition(Blueprint);const int32 Type=Blueprint;
        if(Decoration(Type))return DecorationDialog(Type);
        TSharedRef<SVerticalBox> Body=DialogBody(String(B,TEXT("name"),TEXT("Building")));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(String(B,TEXT("texture")),190,160)];
        Details->AddSlot().AutoHeight().Padding(4,10)[Text(String(B,TEXT("description")),12,BYMUI::Ink,false,492)];
        if(Object(BuildOption(Type),TEXT("trap")))
        {
            const auto TrapHelp=LiveText([this,Type](){return TrapRulesText(Object(BuildOption(Type),TEXT("trap")));},11,Muted,false,492);
            Details->AddSlot().AutoHeight().Padding(4,8)[TrapHelp];RecordLayoutProbe(TEXT("TrapRules"),TrapHelp);
        }
        if(Object(BuildOption(Type),TEXT("railgun")))
        {
            const auto Stats=LiveText([this,Type](){return RailgunStatsText(Object(BuildOption(Type),TEXT("railgun")));},12,Ink,true,492);
            const auto Help=LiveText([this,Type](){return RailgunRulesText(Object(BuildOption(Type),TEXT("railgun")));},11,Muted,false,492);
            Details->AddSlot().AutoHeight().Padding(4,5)[Stats];Details->AddSlot().AutoHeight().Padding(4,8)[Help];
            RecordLayoutProbe(TEXT("RailgunStats"),Stats);RecordLayoutProbe(TEXT("RailgunRules"),Help);
        }
        Details->AddSlot().AutoHeight().Padding(4,5)[LiveText([this,Type](){const auto O=BuildOption(Type);return TEXT("Cost: ")+YardCost(Object(O,TEXT("costs")),Type);},12,BYMUI::Ink,false,492)];
        Details->AddSlot().AutoHeight().Padding(4,5)[LiveText([this,Type](){const auto O=BuildOption(Type);return TEXT("Build time: ")+Duration(Number(O,TEXT("time")))+TEXT("   Built: ")+Count(Number(O,TEXT("owned")))+TEXT(" / ")+Count(Number(O,TEXT("limit")));},12,BYMUI::Ink,false,492)];
        Details->AddSlot().AutoHeight().Padding(4,5)[Text(String(B,TEXT("requirementsText")),11,Muted,false,492)];
        Details->AddSlot().AutoHeight().Padding(4,7)[LiveText([this,Type](){return String(BuildOption(Type),TEXT("reason"));},12,Red,false,492)];
        const auto Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];
        const auto Build=Button(TEXT("Build"),[this,Type](){BeginBuildingPlacement(Type);},[this,Type](){return CanBeginBuildingPlacement(Type);});
        const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Back"),[this](){ShowPopup(TEXT("Construction"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Build];
        Body->AddSlot().AutoHeight()[Actions];
        RecordLayoutProbe(TEXT("BlueprintScroll"),Scroll);RecordLayoutProbe(TEXT("BlueprintActions"),Actions);RecordLayoutProbe(TEXT("BlueprintBuild"),Build);
        return Frame(Body,560,520);
    }
    TSharedRef<SWidget> DecorationDialog(int32 Type)
    {
        using namespace BYMUI;const auto Offer=Decoration(Type),D=Definition(Type);
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Decoration"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(String(Offer,TEXT("texture"),String(D,TEXT("texture"))),190,160)];
        Details->AddSlot().AutoHeight().Padding(0,8)[Text(String(Offer,TEXT("name")),16,Ink,true,490)];
        Details->AddSlot().AutoHeight().Padding(0,5)[Text(PlainText(String(D,TEXT("description"))),12,Muted,false,490)];
        Details->AddSlot().AutoHeight().Padding(0,6)[LiveText([this,Type]()
        {
            const auto Item=Decoration(Type);const double Limit=Number(Item,TEXT("limit"));
            return TEXT("Cost: ")+Count(Number(Item,TEXT("price")))+TEXT(" Shiny\nOwned: ")+Count(Number(Item,TEXT("owned")))
                +(Limit>0?TEXT(" / ")+Count(Limit):FString());
        },12,Ink,true,490)];
        const TSharedRef<SWidget> Status=LiveText([this,Type](){return String(Decoration(Type),TEXT("reason"));},11,Red,false,490);
        Details->AddSlot().AutoHeight().Padding(0,8)[Status];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Back"),[this](){BuildGroup=4;ShowPopup(TEXT("Construction"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Place"),[this,Type]()
            {
                if(!PC.IsValid())return;PC->SelectedBuildingType=Type;PC->PlacementMode=TEXT("decorate");
                PC->StatusMessage=TEXT("Choose a clear position for ")+String(Decoration(Type),TEXT("name"))+TEXT(". Shiny is spent only when placement succeeds.");ClosePopup();
            },[this,Type](){return ViewingHome()&&!Battle()&&Bool(Decoration(Type),TEXT("canBuy"));})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);RecordLayoutProbe(TEXT("Status"),Scroll);
        return Frame(Body,560,520);
    }
    FString CollectorStatus(const FString& Id)const
    {
        using namespace BYMUI;const auto Item=Building(Id);const FString State=String(Item,TEXT("productionState"));
        if(State==TEXT("full"))return TEXT("Collector full - collect resources to restart production.");
        if(State==TEXT("damaged"))return TEXT("Production paused - repair to at least half health.");
        if(State==TEXT("upgrading"))return TEXT("Production paused while upgrading.");
        if(State==TEXT("constructing"))return TEXT("Production begins after construction finishes.");
        if(State==TEXT("producing"))
        {
            const double Remaining=FMath::Max(0.,Number(Item,TEXT("productionRemaining"))-(ServerNow()-SampleTime));
            return TEXT("Next batch: ")+Duration(Remaining)+TEXT("   ")+Count(Number(Item,TEXT("productionBatch")))
                +TEXT(" every ")+Duration(Number(Item,TEXT("productionCycleSeconds")));
        }
        return TEXT("Production is paused.");
    }
    FString BuildingWorkStatus(const FString& Id)const
    {
        using namespace BYMUI;const auto Item=Building(Id);const FString Kind=String(Item,TEXT("jobKind"),TEXT("none"));
        if(Kind==TEXT("none"))return FString();
        const FString Label=Kind==TEXT("upgrade")?TEXT("Upgrade to level ")+Count(Number(Item,TEXT("targetLevel"))):TEXT("Construction");
        const FString Pause=String(Item,TEXT("workPausedReason"));
        if(Pause==TEXT("worker_walking"))return Label+TEXT(" - your worker is on the way.\nWork remaining: ")+Duration(Number(Item,TEXT("workRemaining")));
        if(!Pause.IsEmpty())
            return Label+TEXT(" paused - ")+(Pause==TEXT("repairing")?TEXT("repairs must finish first."):TEXT("repair this building to full health."))
                +TEXT("\nWork remaining: ")+Duration(Number(Item,TEXT("workRemaining")));
        const double Deadline=Number(Item,TEXT("workReadyAt"));
        const double Remaining=Deadline>0?FMath::Max(0.,Deadline-ServerNow()):Number(Item,TEXT("workRemaining"));
        return Remaining>0?Label+TEXT(" finishes in ")+Duration(Remaining):Label+TEXT(" is finishing...");
    }
    FString BuildingRepairStatus(const FString& Id)const
    {
        using namespace BYMUI;const auto Item=Building(Id);
        if(!Bool(Item,TEXT("repairing")))return FString();
        const double Deadline=Number(Item,TEXT("repairReadyAt"));
        const double Remaining=Deadline>0?FMath::Max(0.,Deadline-ServerNow()):Number(Item,TEXT("repairRemaining"));
        return Remaining>0?TEXT("Repair to full health: ")+Duration(Remaining):TEXT("Finishing repair...");
    }
    bool CancellationStillCurrent()const
    {
        const auto Item=Building(CancelBuildingId);
        return ViewingOwnYard()&&Item.IsValid()&&!CancelBuildingJob.IsEmpty()
            &&BYMUI::String(Item,TEXT("jobId"))==CancelBuildingJob&&BYMUI::String(Item,TEXT("jobKind"))==CancelBuildingKind;
    }
    void ConfirmBuildingCancellation(const FString& Id)
    {
        const auto Item=Building(Id);const FString Kind=BYMUI::String(Item,TEXT("jobKind"));
        const FString Job=BYMUI::String(Item,TEXT("jobId"));
        if(Job.IsEmpty()||(Kind!=TEXT("construction")&&Kind!=TEXT("upgrade")))return;
        CancelBuildingId=Id;CancelBuildingJob=Job;CancelBuildingKind=Kind;
        ShowPopup(TEXT("CancelBuilding"));
    }
    TSharedRef<SWidget> CancelBuildingDialog()
    {
        using namespace BYMUI;const bool bCancelConstruction=CancelBuildingKind==TEXT("construction");
        TSharedRef<SVerticalBox> Body=DialogBody(bCancelConstruction?TEXT("Cancel construction?"):TEXT("Cancel upgrade?"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(4,8)[Text(bCancelConstruction
            ?TEXT("The unfinished building will be removed. Its construction progress will be lost.")
            :TEXT("The building will keep its current level. Progress toward the next level will be lost."),12,Ink,false,492)];
        Details->AddSlot().AutoHeight().Padding(4,10)[LiveText([this]()
        {
            if(!CancellationStillCurrent())return FString(TEXT("This job has changed or finished. Return to the building to see its current state."));
            const auto Refund=BYMUI::Object(Building(CancelBuildingId),TEXT("cancelRefund"));
            const double Total=BYMUI::Number(Refund,TEXT("twigs"))+BYMUI::Number(Refund,TEXT("pebbles"))
                +BYMUI::Number(Refund,TEXT("putty"))+BYMUI::Number(Refund,TEXT("goo"));
            return Total>0?TEXT("Refund: ")+YardCost(Refund,static_cast<int32>(BYMUI::Number(Building(CancelBuildingId),TEXT("type")))):FString(TEXT("Refund: 0 - no resources can be returned."));
        },12,Green,true,492)];
        Details->AddSlot().AutoHeight().Padding(4,4)[Text(TEXT("Refunds are limited by the free space in your resource storage."),11,Muted,false,492)];
        Details->AddSlot().AutoHeight().Padding(4,8)[LiveText([this](){return CancellationStillCurrent()?BYMUI::String(Building(CancelBuildingId),TEXT("cancelReason")):FString();},11,Red,false,492)];
        Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
        Body->AddSlot().AutoHeight().Padding(0,10)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowPopup(TEXT("Building"));})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(bCancelConstruction?TEXT("Cancel construction"):TEXT("Cancel upgrade"),[this]()
                {
                    // A job identity captured when the confirmation opened prevents
                    // this request from cancelling replacement work after a refresh.
                    TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
                    Request->SetStringField(TEXT("building"),CancelBuildingId);Request->SetStringField(TEXT("job"),CancelBuildingJob);
                    Command(CancelBuildingKind==TEXT("construction")?TEXT("cancelConstruction"):TEXT("cancelUpgrade"),Request);
                    ShowPopup(TEXT("Building"));
                },[this]()
                {
                    return CancellationStillCurrent()&&!Battle()&&BYMUI::Bool(Building(CancelBuildingId),
                        CancelBuildingKind==TEXT("construction")?TEXT("canCancelConstruction"):TEXT("canCancelUpgrade"));
                })]];
        return Frame(Body,560,390);
    }
    TSharedRef<SWidget> BuildingDialog()
    {
        using namespace BYMUI;const FString Id=SelectedBuilding;const auto B=Building(Id);
        const bool IsTrap=Object(B,TEXT("trap")).IsValid();
        TSharedRef<SVerticalBox> Body=DialogBody(String(B,TEXT("name"),TEXT("Building")));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[Image(String(B,TEXT("texture")),180,145)];
        Details->AddSlot().AutoHeight().Padding(4,7)[LiveText([this,Id](){const auto Item=Building(Id);return TEXT("Level ")+Count(Number(Item,TEXT("level")))+TEXT("   Health ")+Count(Number(Item,TEXT("hp")))+TEXT(" / ")+Count(Number(Item,TEXT("maxHp")));},12,BYMUI::Ink,false,492)];
        if(IsTrap)
        {
            const auto TrapStatus=LiveText([this,Id](){return TrapStatusText(Id);},12,Ink,true,492);
            const auto TrapHelp=LiveText([this,Id](){return TrapRulesText(Object(Building(Id),TEXT("trap")));},11,Muted,false,492);
            Details->AddSlot().AutoHeight().Padding(4,5)[TrapStatus];Details->AddSlot().AutoHeight().Padding(4,5)[TrapHelp];
            RecordLayoutProbe(TEXT("TrapStatus"),TrapStatus);RecordLayoutProbe(TEXT("TrapRules"),TrapHelp);
        }
        if(Object(B,TEXT("railgun")))
        {
            const auto Stats=LiveText([this,Id](){return RailgunStatsText(Object(Building(Id),TEXT("railgun")));},12,Ink,true,492);
            const auto Help=LiveText([this,Id](){return RailgunRulesText(Object(Building(Id),TEXT("railgun")));},11,Muted,false,492);
            Details->AddSlot().AutoHeight().Padding(4,5)[Stats];Details->AddSlot().AutoHeight().Padding(4,5)[Help];
            RecordLayoutProbe(TEXT("RailgunStats"),Stats);RecordLayoutProbe(TEXT("RailgunRules"),Help);
        }
        Details->AddSlot().AutoHeight().Padding(4,5)
            [SNew(SBox).Visibility_Lambda([this,Id](){return String(Building(Id),TEXT("jobKind"),TEXT("none"))!=TEXT("none")?EVisibility::Visible:EVisibility::Collapsed;})
                [LiveText([this,Id](){return BuildingWorkStatus(Id);},12,Muted,false,492)]];
        Details->AddSlot().AutoHeight().Padding(4,5)
            [SNew(SBox).Visibility_Lambda([this,Id](){return Bool(Building(Id),TEXT("repairing"))?EVisibility::Visible:EVisibility::Collapsed;})
                [LiveText([this,Id](){return BuildingRepairStatus(Id);},12,Green,false,492)]];
        if(ViewingOwnYard())
        {
            if(Number(B,TEXT("type"))>=1&&Number(B,TEXT("type"))<=4)
            {
                Details->AddSlot().AutoHeight().Padding(4,4)[LiveText([this,Id]()
                {
                    const auto Item=Building(Id);
                    return TEXT("Stored: ")+Count(Number(Item,TEXT("stored")))+TEXT(" / ")+Count(Number(Item,TEXT("collectorCapacity")));
                },12,Ink,true,492)];
                Details->AddSlot().AutoHeight().Padding(4,3)[LiveText([this,Id](){return CollectorStatus(Id);},11,Muted,false,492)];
                Details->AddSlot().AutoHeight().Padding(0,5)[Button(TEXT("Collect resources"),[this,Id](){BuildingCommand(TEXT("collect"),Id);},
                    [this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canCollect"));})];
                Details->AddSlot().AutoHeight().Padding(4,2)[LiveText([this,Id](){return String(Building(Id),TEXT("collectReason"));},10,Red,false,492)];
                const TSharedRef<SWidget> ProductionClock=LiveText([this](){return ProductionOverdriveStatus();},11,Ink,true,492);
                const TSharedRef<SWidget> ProductionShortcut=Button(TEXT("Production Overdrive"),[this](){OpenStoreConsumable(TEXT("POD"));},
                    [this](){return !Battle()&&Product(TEXT("POD")).IsValid();});
                Details->AddSlot().AutoHeight().Padding(4,5)[ProductionClock];
                Details->AddSlot().AutoHeight().Padding(0,3)[ProductionShortcut];
                RecordLayoutProbe(TEXT("ProductionClock"),ProductionClock);RecordLayoutProbe(TEXT("ProductionShortcut"),ProductionShortcut);
            }
            TSharedRef<SVerticalBox> Upgrade=SNew(SVerticalBox);
            Upgrade->AddSlot().AutoHeight().Padding(4,5)[LiveText([this,Id]()
            {const auto Item=Building(Id);return Bool(Item,TEXT("upgradeAvailable"))?TEXT("Upgrade: ")+YardCost(Object(Item,TEXT("upgradeCosts")),static_cast<int32>(Number(Item,TEXT("type"))))+TEXT("   ")+Duration(Number(Item,TEXT("upgradeSeconds"))):TEXT("Maximum level reached");},11,BYMUI::Ink,false,492)];
            Upgrade->AddSlot().AutoHeight().Padding(4,4)[LiveText([this,Id](){return String(Building(Id),TEXT("upgradeReason"));},11,Red,false,492)];
            if(Number(B,TEXT("type"))==118)
            {
                const auto NextStats=LiveText([this,Id](){return RailgunUpgradeText(Id);},11,Muted,false,492);
                Upgrade->AddSlot().AutoHeight().Padding(4,5)[NextStats];RecordLayoutProbe(TEXT("RailgunNextStats"),NextStats);
            }
            const auto UpgradeButton=Button(TEXT("Upgrade"),[this,Id](){BeginBuildingUpgrade(Id);},[this,Id](){return CanUpgradeBuilding(Id);});
            Upgrade->AddSlot().AutoHeight().Padding(0,7)[UpgradeButton];
            if(Number(B,TEXT("type"))==118){RecordLayoutProbe(TEXT("RailgunUpgrade"),UpgradeButton);RecordLayoutProbe(TEXT("RailgunUpgradePanel"),Upgrade);}
            Details->AddSlot().AutoHeight()
                [SNew(SBox).Visibility_Lambda([this,Id](){return !Object(Building(Id),TEXT("trap"))&&String(Building(Id),TEXT("jobKind"),TEXT("none"))==TEXT("none")?EVisibility::Visible:EVisibility::Collapsed;})[Upgrade]];
            if(Number(B,TEXT("type"))==51)
            {
                const auto CatapultHelp=Text(TEXT("The Catapult supports your invasions with resources from your own yard. Level 1 unlocks Twig Missiles; level 2 unlocks Pebble Bombs; level 3 unlocks Putty Rage. The original Catapult has four upgrade levels. Each resource can be fired once in an invasion."),11,Muted,false,492);
                Details->AddSlot().AutoHeight().Padding(4,8)[CatapultHelp];RecordLayoutProbe(TEXT("CatapultBuildingHelp"),CatapultHelp);
                RecordLayoutProbe(TEXT("CatapultBuildingUpgrade"),Upgrade);
            }
            if(Number(B,TEXT("type"))==10)Details->AddSlot().AutoHeight().Padding(0,3)
                [SNew(SBox).ToolTipText_Lambda([this](){return FText::FromString(BYMUI::String(PlannerState(),TEXT("reason")));})
                    [Button(TEXT("Open Yard Planner"),[this](){ShowPlanner();},[this](){return PlannerAvailable();})]];
            if(Number(B,TEXT("type"))==114||Number(B,TEXT("type"))==119)Details->AddSlot().AutoHeight().Padding(0,3)
                [Button(Number(B,TEXT("type"))==119?TEXT("Open Champion Chamber"):TEXT("Open Champion Cage"),[this,Id](){ShowChampions(BYMUI::Number(Building(Id),TEXT("type"))==119?2:0);})];
            if(Number(B,TEXT("type"))==11)Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Open Map Room"),[this](){OpenMapRoom();})];
            if(Number(B,TEXT("type"))==12)Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Open General Store"),[this](){ShowPopup(TEXT("Store"));})];
            Details->AddSlot().AutoHeight().Padding(0,3)
                [SNew(SBox).Visibility_Lambda([this,Id](){return SpeedupJob(Id)?EVisibility::Visible:EVisibility::Collapsed;})
                    [Button(TEXT("Speed up work"),[this,Id](){OpenBuildingSpeedup(Id);})]];
            if(Number(B,TEXT("type"))==13||Number(B,TEXT("type"))==15)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Open Hatchery"),[this,Id](){ShowArmy(0,TEXT(""),BYMUI::Number(Building(Id),TEXT("type"))==13?Id:FString());})];
            if(Number(B,TEXT("type"))==16)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Open Hatchery Control Center"),[this](){ShowArmy(0);},[this](){return HasHCC();})];
            if(Number(B,TEXT("type"))==9||Number(B,TEXT("type"))==15)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Juice monsters"),[this](){ShowPopup(TEXT("Juicer"));},[this](){return HasJuicer();})];
            if(Number(B,TEXT("type"))==8)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Unlock monsters"),[this](){ShowArmy(1);})];
            if(Number(B,TEXT("type"))==26)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Research monsters"),[this](){ShowArmy(2);})];
            if(Number(B,TEXT("type"))==116)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Open Monster Lab"),[this](){ShowLab();},[this](){return BYMUI::Bool(Lab(),TEXT("present"));})];
            if(ViewingHome()&&(Number(B,TEXT("type"))==133||Number(B,TEXT("type"))==134))
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(Number(B,TEXT("type"))==134?TEXT("Open Chaos Lab"):TEXT("Open Chaos Factory"),[this,Id](){ShowChaos(BYMUI::Number(Building(Id),TEXT("type"))==134);})];
            if(Number(B,TEXT("type"))==22)
                Details->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Manage Monster Bunker"),[this,Id](){ShowBunker(Id);},
                    [this,Id](){return Number(Building(Id),TEXT("level"))>0&&Bunker(Id).IsValid();})];
            if(!IsTrap)Details->AddSlot().AutoHeight().Padding(0,4)
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)
                        [SNew(SBox).ToolTipText_Lambda([this,Id](){return FText::FromString(String(Building(Id),TEXT("repairReason")));})
                            [Button(TEXT("Repair"),[this,Id](){BuildingCommand(TEXT("repair"),Id);},[this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canRepair"));})]]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)
                        [SNew(SBox).ToolTipText_Lambda([this,Id](){return FText::FromString(String(Building(Id),TEXT("moveReason")));})
                            [Button(TEXT("Move"),[this,Id](){if(PC.IsValid()){PC->SelectedBuilding=Id;PC->PlacementMode=TEXT("move");PC->StatusMessage=TEXT("Choose a clear position for this building.");ClosePopup();}},[this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canMove"));})]]];
            if(IsTrap)
            {
                const auto Move=Button(TEXT("Move trap"),[this,Id]()
                    {if(PC.IsValid()){PC->SelectedBuilding=Id;PC->PlacementMode=TEXT("move");PC->StatusMessage=TEXT("Choose a clear position for this trap.");ClosePopup();}},
                    [this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canMove"));});
                Details->AddSlot().AutoHeight().Padding(0,4)[Move];RecordLayoutProbe(TEXT("TrapMove"),Move);
                const auto Recycle=Button(TEXT("Recycle trap"),[this,Id](){BeginTrapRecycling(Id);},
                    [this,Id](){return !Battle()&&Bool(Object(Building(Id),TEXT("trap")),TEXT("canRecycle"));});
                Details->AddSlot().AutoHeight().Padding(0,4)[SNew(SBox)
                    .ToolTipText_Lambda([this,Id](){return FText::FromString(String(Object(Building(Id),TEXT("trap")),TEXT("recycleReason")));})[Recycle]];
                RecordLayoutProbe(TEXT("TrapRecycle"),Recycle);
            }
            if(!IsTrap&&Number(B,TEXT("level"))>0)
            {
                const auto Recycle=Button(TEXT("Recycle building"),[this,Id](){BeginBuildingRecycling(Id);},
                    [this,Id](){return ViewingOwnYard()&&!Battle()&&Bool(Object(Building(Id),TEXT("recycle")),TEXT("canRecycle"));});
                const auto Reason=LiveText([this,Id](){return String(Object(Building(Id),TEXT("recycle")),TEXT("reason"));},10,Red,false,492);
                Details->AddSlot().AutoHeight().Padding(0,4)[Recycle];Details->AddSlot().AutoHeight().Padding(4,2)[Reason];
                RecordLayoutProbe(TEXT("BuildingRecycle"),Recycle);RecordLayoutProbe(TEXT("BuildingRecycleReason"),Reason);
            }
            const TSharedRef<SWidget> RepairAllShortcut=Button(TEXT("Instant yard repair"),[this](){OpenStoreConsumable(TEXT("FIX"));},
                [this](){return !Battle()&&Product(TEXT("FIX")).IsValid();});
            const TSharedRef<SWidget> StartRepairsShortcut=Button(TEXT("Start all repairs (free)"),[this](){StartAllRepairs();},
                [this](){return !Battle()&&Bool(Shop(),TEXT("canStartAllRepairs"));});
            Details->AddSlot().AutoHeight().Padding(0,4)
                [SNew(SBox).Visibility_Lambda([this](){return Number(Product(TEXT("FIX")),TEXT("damagedCount"))>0?EVisibility::Visible:EVisibility::Collapsed;})
                    [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,4)[StartRepairsShortcut]
                        +SVerticalBox::Slot().AutoHeight()[RepairAllShortcut]]];
            RecordLayoutProbe(TEXT("RepairAllShortcut"),RepairAllShortcut);
            RecordLayoutProbe(TEXT("StartAllRepairs"),StartRepairsShortcut);
            Details->AddSlot().AutoHeight().Padding(0,4)
                [SNew(SBox).Visibility_Lambda([this,Id](){return String(Building(Id),TEXT("jobKind"))==TEXT("construction")?EVisibility::Visible:EVisibility::Collapsed;})
                    .ToolTipText_Lambda([this,Id](){return FText::FromString(String(Building(Id),TEXT("cancelReason")));})
                    [Button(TEXT("Cancel construction"),[this,Id](){ConfirmBuildingCancellation(Id);},[this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canCancelConstruction"));})]];
            Details->AddSlot().AutoHeight().Padding(0,4)
                [SNew(SBox).Visibility_Lambda([this,Id](){return String(Building(Id),TEXT("jobKind"))==TEXT("upgrade")?EVisibility::Visible:EVisibility::Collapsed;})
                    .ToolTipText_Lambda([this,Id](){return FText::FromString(String(Building(Id),TEXT("cancelReason")));})
                    [Button(TEXT("Cancel upgrade"),[this,Id](){ConfirmBuildingCancellation(Id);},[this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canCancelUpgrade"));})]];
        }
        else if(ViewingOwnedMapSite())
        {
            Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("This captured territory keeps its original buildings. You can repair and reposition its defenses; its central structure stays fixed."),11,Muted,false,492)];
            Details->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("Repair territory"),[this]()
            {
                const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("cell"),String(ViewedMapCell(),TEXT("id")));
                Command(TEXT("mapRepair"),Request);
            },[this](){return !Battle()&&Bool(ViewedMapCell(),TEXT("canRepair"));})];
            Details->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("Move building"),[this,Id]()
            {
                if(!PC.IsValid())return;PC->SelectedBuilding=Id;PC->PlacementMode=TEXT("move");
                PC->StatusMessage=TEXT("Choose a clear position inside this territory.");ClosePopup();
            },[this,Id](){return !Battle()&&Bool(Building(Id),TEXT("canMove"));})];
            Details->AddSlot().AutoHeight().Padding(4,4)[LiveText([this,Id](){return String(Building(Id),TEXT("moveReason"));},11,Red,false,492)];
            Details->AddSlot().AutoHeight().Padding(0,6)[Button(TEXT("Open Map Room"),[this](){OpenMapRoom();})];
        }
        Details->AddSlot().AutoHeight().Padding(4,8)[Text(String(B,TEXT("description")),11,Muted,false,492)];
        const auto BuildingScroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];Body->AddSlot().FillHeight(1)[BuildingScroll];
        if(Number(B,TEXT("type"))==118)RecordLayoutProbe(TEXT("RailgunBuildingScroll"),BuildingScroll);
        const bool Collector=Number(B,TEXT("type"))>=1&&Number(B,TEXT("type"))<=4;
        return Frame(Body,560,Collector&&ViewingOwnYard()?690:610);
    }
    int32 BunkerSelectedCount(const FString& Type)const{return BunkerSelection.FindRef(Type);}
    int64 BunkerSelectionCost()const
    {
        int64 Total=0;
        for(const TPair<FString,int32>& Entry:BunkerSelection)
        {
            const int64 Goo=static_cast<int64>(BYMUI::Number(BunkerOption(SelectedBunker,Entry.Key),TEXT("sourceGoo")));
            // MONSTERBUNKERPOPUP.GetCost truncates each species' batch before
            // Transfer adds the batches; do not round each individual monster.
            if(Entry.Value>0)Total+=Goo*Entry.Value/2;
        }
        return Total;
    }
    int64 BunkerSelectionHousing()const
    {
        int64 Total=0;
        for(const TPair<FString,int32>& Entry:BunkerSelection)
            if(Entry.Value>0)Total+=static_cast<int64>(BYMUI::Number(BunkerOption(SelectedBunker,Entry.Key),TEXT("housing")))*Entry.Value;
        return Total;
    }
    FString BunkerSelectionReason()const
    {
        using namespace BYMUI;const auto State=Bunker(SelectedBunker);
        if(!ViewingHome()||!State)return TEXT("Manage a Monster Bunker in your own yard.");
        if(!Bool(State,TEXT("canManage")))return String(State,TEXT("reason"),TEXT("This Bunker cannot be managed right now."));
        int32 Selected=0;
        for(const TPair<FString,int32>& Entry:BunkerSelection)if(Entry.Value>0)
        {
            const auto Option=BunkerOption(SelectedBunker,Entry.Key);Selected+=Entry.Value;
            if(!Option||!Bool(Option,TEXT("canTransfer")))return MonsterName(Entry.Key)+TEXT(": ")+String(Option,TEXT("transferReason"),TEXT("This monster is no longer available."));
            if(Entry.Value>Number(Option,TEXT("ready"))||Entry.Value>Number(Option,TEXT("maxTransfer")))
                return TEXT("Reduce the selected ")+MonsterName(Entry.Key)+TEXT(" quantity, or clear the selection, to match the available monsters, Putty and Bunker space.");
        }
        if(Selected==0)return TEXT("Choose monsters from Housing with the + buttons.");
        if(Number(State,TEXT("used"))+BunkerSelectionHousing()>Number(State,TEXT("capacity")))return TEXT("The selected monsters exceed the Bunker's remaining capacity.");
        if(BunkerSelectionCost()>Number(Object(Home(),TEXT("resources")),TEXT("putty")))return TEXT("Not enough Putty to transfer the selected monsters.");
        return FString();
    }
    bool CanSelectBunkerMonster(const FString& Type)const
    {
        using namespace BYMUI;const auto State=Bunker(SelectedBunker),Option=BunkerOption(SelectedBunker,Type);
        if(!ViewingHome()||!Bool(State,TEXT("canManage"))||!Bool(Option,TEXT("canTransfer")))return false;
        const int32 Selected=BunkerSelectedCount(Type);
        if(Selected>=Number(Option,TEXT("ready"))||Selected>=Number(Option,TEXT("maxTransfer")))return false;
        const int64 Goo=static_cast<int64>(Number(Option,TEXT("sourceGoo")));
        const int64 ExtraCost=Goo*(Selected+1)/2-Goo*Selected/2;
        return Number(State,TEXT("used"))+BunkerSelectionHousing()+Number(Option,TEXT("housing"))<=Number(State,TEXT("capacity"))
            &&BunkerSelectionCost()+ExtraCost<=Number(Object(Home(),TEXT("resources")),TEXT("putty"));
    }
    TSharedRef<SWidget> BunkerSelectionButton(const FString& Type,bool Add)
    {
        return SNew(SBox).WidthOverride(22).HeightOverride(26)
            [SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(0).IsFocusable(false)
                .ToolTipText(FText::FromString(Add?TEXT("Select one monster for transfer"):TEXT("Remove one monster from the selection")))
                .IsEnabled_Lambda([this,Type,Add](){return Idle()&&(Add?CanSelectBunkerMonster(Type):BunkerSelectedCount(Type)>0);})
                .OnClicked_Lambda([this,Type,Add]()
                {
                    if(Add)
                    {if(CanSelectBunkerMonster(Type))++BunkerSelection.FindOrAdd(Type);}
                    else if(BunkerSelectedCount(Type)>1)--BunkerSelection.FindOrAdd(Type);
                    else BunkerSelection.Remove(Type);
                    return FReply::Handled();
                })
                [SNew(STextBlock).Text(FText::FromString(Add?TEXT("+"):TEXT("-"))).Font(BYMUI::ButtonFont(11))
                    .ColorAndOpacity(BYMUI::White).Justification(ETextJustify::Center)]];
    }
    TSharedRef<SWidget> BunkerReadyRow(const FString& Type)
    {
        using namespace BYMUI;const FString Id=SelectedBunker;
        const auto Monster=MonsterDefinition(Type);
        return SNew(SBox).HeightOverride(44)
            [SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/2578.png"))).Visibility(EVisibility::HitTestInvisible)]
                +SOverlay::Slot().Padding(4,2)
                    [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,5,0)
                            [Image(String(Monster,TEXT("menuTexture"),MonsterArt(Monster,false)),34,36)]
                        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                            [SNew(SVerticalBox)
                                +SVerticalBox::Slot().AutoHeight()[Text(MonsterName(Type),10,Ink,true)]
                                +SVerticalBox::Slot().AutoHeight()
                                    [SNew(SHorizontalBox)
                                        +SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)
                                            [SNew(STextBlock).Font(Font(9)).Text_Lambda([this,Id,Type]()
                                            {
                                                const double Available=FMath::Max(0.,Number(BunkerOption(Id,Type),TEXT("ready"))-BunkerSelectedCount(Type));
                                                return FText::FromString(TEXT("Ready: ")+Count(Available));
                                            }).ColorAndOpacity_Lambda([this,Id,Type]()
                                                {return Number(BunkerOption(Id,Type),TEXT("ready"))<=BunkerSelectedCount(Type)?Red:Ink;})]
                                        +SHorizontalBox::Slot().AutoWidth()
                                            [SNew(STextBlock).Font(Font(9)).Text_Lambda([this,Type]()
                                                {return FText::FromString(TEXT("Selected: ")+Count(BunkerSelectedCount(Type)));})
                                                .ColorAndOpacity_Lambda([this,Type](){return BunkerSelectedCount(Type)>0?Red:FLinearColor(.55f,.55f,.55f);})]]]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,2,0)[BunkerSelectionButton(Type,false)]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[BunkerSelectionButton(Type,true)]]];
    }
    bool BunkerDismissStillCurrent()const
    {
        const auto Option=BunkerOption(DismissBunkerId,DismissBunkerType);
        return ViewingHome()&&SelectedBunker==DismissBunkerId&&Option.IsValid()&&DismissBunkerExpectedStored>0
            &&BYMUI::Number(Option,TEXT("stored"))==DismissBunkerExpectedStored;
    }
    void ConfirmBunkerDismiss(const FString& Type)
    {
        const auto Option=BunkerOption(SelectedBunker,Type);
        if(!ViewingHome()||!BYMUI::Bool(Option,TEXT("canDismiss")))return;
        DismissBunkerId=SelectedBunker;DismissBunkerType=Type;
        DismissBunkerExpectedStored=static_cast<int32>(BYMUI::Number(Option,TEXT("stored")));
        ShowPopup(TEXT("DismissBunker"));
    }
    TSharedRef<SWidget> BunkerStoredRow(const FString& Type)
    {
        using namespace BYMUI;const FString Id=SelectedBunker;const auto Monster=MonsterDefinition(Type);
        return SNew(SBox).HeightOverride(44)
            [SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/2583.png"))).Visibility(EVisibility::HitTestInvisible)]
                +SOverlay::Slot().Padding(4,2)
                    [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,5,0)
                            [Image(String(Monster,TEXT("menuTexture"),MonsterArt(Monster,false)),34,36)]
                        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                            [SNew(SVerticalBox)
                                +SVerticalBox::Slot().AutoHeight()[Text(MonsterName(Type),10,Ink,true)]
                                +SVerticalBox::Slot().AutoHeight()[LiveText([this,Id,Type]()
                                    {return TEXT("Stored: ")+Count(Number(BunkerOption(Id,Type),TEXT("stored")));},10,Muted)]]
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3,0,0,0)
                            [SNew(SBox).WidthOverride(56).HeightOverride(28)
                                [SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(2).IsFocusable(false)
                                    .ToolTipText_Lambda([this,Id,Type]()
                                    {
                                        const auto Option=BunkerOption(Id,Type);
                                        if(HasJuicer())return FText::FromString(Bool(Option,TEXT("canJuice"))?TEXT("Send one defender to your Monster Juicer for Goo."):String(Option,TEXT("juiceReason")));
                                        return FText::FromString(Bool(Option,TEXT("canDismiss"))?FString(TEXT("Remove one monster permanently. No refund or return to Housing.")):String(Option,TEXT("dismissReason")));
                                    })
                                    .IsEnabled_Lambda([this,Id,Type](){return Idle()&&ViewingHome()&&Bool(BunkerOption(Id,Type),HasJuicer()?TEXT("canJuice"):TEXT("canDismiss"));})
                                    .OnClicked_Lambda([this,Type](){if(HasJuicer())ConfirmBunkerJuice(Type);else ConfirmBunkerDismiss(Type);return FReply::Handled();})
                                    [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(HasJuicer()?TEXT("Juice"):TEXT("Remove"));})
                                        .Font(ButtonFont(9)).ColorAndOpacity(White).Justification(ETextJustify::Center)]]]]];
    }
    TSharedRef<SWidget> BunkerCapacityBar()
    {
        // MONSTERBUNKERPOPUP.mcStorage uses the original background/bars/frame
        // at 0.3550415 horizontal scale (535 source pixels -> about 190).
        using namespace BYMUI;
        TSharedRef<SOverlay> Layers=SNew(SOverlay);
        Layers->AddSlot()[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/236.png"))).Visibility(EVisibility::HitTestInvisible)];
        for(int32 Layer=0;Layer<2;++Layer)
        {
            const bool IncludeSelection=Layer==0;
            Layers->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Center)
                [SNew(SBox).HeightOverride(30).Visibility(EVisibility::HitTestInvisible)
                    .WidthOverride_Lambda([this,IncludeSelection]()
                    {
                        const auto State=Bunker(SelectedBunker);const double Capacity=BYMUI::Number(State,TEXT("capacity"));
                        const double Used=BYMUI::Number(State,TEXT("used"))+(IncludeSelection?BunkerSelectionHousing():0);
                        return FOptionalSize(static_cast<float>(Capacity>0?190.*FMath::Clamp(Used/Capacity,0.,1.):0.));
                    })
                    [SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/1253.png")))
                        .ColorAndOpacity(FLinearColor(1.f,1.f,1.f,IncludeSelection?.4f:1.f))]];
        }
        Layers->AddSlot()[SNew(SImage).Image(ImageBrush(TEXT("source_client/shapes/1620.png"))).Visibility(EVisibility::HitTestInvisible)];
        Layers->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
            [LiveText([this]()
            {
                const auto State=Bunker(SelectedBunker);
                return Count(Number(State,TEXT("used"))+BunkerSelectionHousing())+TEXT(" / ")+Count(Number(State,TEXT("capacity")));
            },10,Ink,true)];
        return SNew(SBox).WidthOverride(190).HeightOverride(32).Clipping(EWidgetClipping::ClipToBounds)[Layers];
    }
    TSharedRef<SWidget> BunkerDialog()
    {
        using namespace BYMUI;const FString Id=SelectedBunker;
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Monster Bunker"));
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(TEXT("Housing"),15,Ink,true)]
                +SHorizontalBox::Slot().AutoWidth().Padding(12,0).VAlign(VAlign_Center)[Text(TEXT("Capacity"),11,Ink,true)]
                +SHorizontalBox::Slot().AutoWidth()[BunkerCapacityBar()]];
        TSharedRef<SScrollBox> Ready=SNew(SScrollBox),Stored=SNew(SScrollBox);
        int32 ReadySpecies=0,StoredSpecies=0;
        TArray<TSharedPtr<FJsonObject>> Options;
        for(const auto& Value:Array(Bunker(Id),TEXT("options")))
            if(Value.IsValid()&&Value->Type==EJson::Object)Options.Add(Value->AsObject());
        Options.Sort([](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
            {return FCString::Atoi(*BYMUI::String(A,TEXT("type")).Mid(1))<FCString::Atoi(*BYMUI::String(B,TEXT("type")).Mid(1));});
        for(const auto& Option:Options)
        {
            const FString Type=String(Option,TEXT("type"));
            // A depleted species stays visible while it has a local selection,
            // so its minus button can correct stale quantities without silently
            // rewriting an in-flight transfer or requiring a complete reset.
            if(Number(Option,TEXT("ready"))>0||BunkerSelectedCount(Type)>0){Ready->AddSlot().Padding(0,0,3,4)[BunkerReadyRow(Type)];++ReadySpecies;}
            if(Number(Option,TEXT("stored"))>0){Stored->AddSlot().Padding(0,0,3,4)[BunkerStoredRow(Type)];++StoredSpecies;}
        }
        if(ReadySpecies==0)Ready->AddSlot().Padding(10,25)[Text(TEXT("No eligible monsters in Housing. Train monsters in your Hatchery first."),12,Muted,false,240)];
        if(StoredSpecies==0)Stored->AddSlot().Padding(10,25)[Text(TEXT("No monsters stored. Select monsters from Housing and transfer them into this Bunker."),12,Muted,false,234)];
        TSharedRef<SVerticalBox> Transfer=SNew(SVerticalBox);
        Transfer->AddSlot().AutoHeight().Padding(3,0,3,7)
            [LiveText([this](){const int64 CostValue=BunkerSelectionCost();return CostValue>0?Count(CostValue)+TEXT("\nPutty"):FString(TEXT("Transfer"));},12,Ink,true)];
        Transfer->AddSlot().AutoHeight()[Button(TEXT(">>"),[this]()
        {
            if(!BunkerSelectionReason().IsEmpty())return;
            TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>(),Selection=MakeShared<FJsonObject>();
            Request->SetStringField(TEXT("building"),SelectedBunker);
            for(const TPair<FString,int32>& Entry:BunkerSelection)if(Entry.Value>0)Selection->SetNumberField(Entry.Key,Entry.Value);
            Request->SetObjectField(TEXT("selection"),Selection);Command(TEXT("bunkerTransfer"),Request);
            // Clear only after the host accepts. A failed or delayed request
            // leaves the visible selection available for correction/retry.
        },[this](){return BunkerSelectionReason().IsEmpty();})];
        Transfer->AddSlot().AutoHeight().Padding(0,8,0,0)[Button(TEXT("Clear"),[this](){BunkerSelection.Reset();},[this](){return BunkerSelection.Num()>0;})];
        Body->AddSlot().FillHeight(1)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(284)[Ready]]
                +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(10,0)[SNew(SBox).WidthOverride(84)[Transfer]]
                +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(278)[Stored]]];
        Body->AddSlot().AutoHeight().Padding(0,10,0,4)[LiveText([this]()
        {
            const FString Reason=BunkerSelectionReason();
            return Reason.IsEmpty()?TEXT("Ready to transfer. These monsters will defend this Bunker during an invasion."):Reason;
        },11,Muted,false,700)];
        Body->AddSlot().AutoHeight().Padding(0,3,0,8)[LiveText([this](){return HasJuicer()
            ?FString(TEXT("Transferred monsters leave Housing. Juice sends a defender to the Juicer permanently and returns Goo on arrival."))
            :FString(TEXT("Transferred monsters leave Housing. Removing a stored monster is permanent and gives no refund."));},10,Muted,false,700)];
        Body->AddSlot().AutoHeight()
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Building details"),[this,Id](){SelectedBuilding=Id;if(PC.IsValid())PC->SelectedBuilding=Id;ShowPopup(TEXT("Building"));})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Open Hatchery"),[this](){ShowArmy(0);})]];
        return Frame(Body,750,560);
    }
    TSharedRef<SWidget> DismissBunkerDialog()
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Remove monster?"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(3,12)[Text(TEXT("Permanently remove one ")+MonsterName(DismissBunkerType)+TEXT(" from this Bunker?"),14,Ink,true,492)];
        Details->AddSlot().AutoHeight().Padding(3,6)[Text(TEXT("The monster will not return to Housing. No Putty, Goo or other resources are refunded."),12,Muted,false,492)];
        Details->AddSlot().AutoHeight().Padding(3,10)[LiveText([this]()
        {
            if(!BunkerDismissStillCurrent())return FString(TEXT("This garrison has changed. Go back and select the monster again."));
            return String(BunkerOption(DismissBunkerId,DismissBunkerType),TEXT("dismissReason"));
        },11,Red,false,492)];
        Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
        Body->AddSlot().AutoHeight()
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowPopup(TEXT("Bunker"));})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Remove one"),[this]()
                {
                    if(!BunkerDismissStillCurrent())return;
                    TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),DismissBunkerId);
                    Request->SetStringField(TEXT("type"),DismissBunkerType);Request->SetNumberField(TEXT("count"),1);
                    Request->SetNumberField(TEXT("expectedStored"),DismissBunkerExpectedStored);Command(TEXT("bunkerDismiss"),Request);
                },[this](){return BunkerDismissStillCurrent()&&Bool(BunkerOption(DismissBunkerId,DismissBunkerType),TEXT("canDismiss"));})]];
        return Frame(Body,560,340);
    }
    FString MonsterState(const FString& Id)const
    {
        using namespace BYMUI;const auto O=MonsterOption(Id);
        const double Unlock=Number(O,TEXT("unlockReadyAt"));
        const double Research=Number(O,TEXT("researchReadyAt"));
        if(Unlock>0)return Unlock>ServerNow()?TEXT("Unlocking: ")+Duration(Unlock-ServerNow()):TEXT("Finishing unlock...");
        if(Research>0)return TEXT("Level ")+Count(Number(O,TEXT("level")))+TEXT(" - ")
            +(Research>ServerNow()?TEXT("researching: ")+Duration(Research-ServerNow()):TEXT("finishing research..."));
        return Bool(O,TEXT("unlocked"))?TEXT("Unlocked - Level ")+Count(Number(O,TEXT("level"))):TEXT("Locked");
    }
    FString MonsterStatValue(const FString& Id,const FString& Key,bool Next=false)const
    {
        using namespace BYMUI;const auto Stats=MonsterStats(Id,Next);
        if(!Stats||!Stats->HasField(*Key))return TEXT("-");
        const double Value=Number(Stats,*Key);
        if(Key==TEXT("time"))return Duration(Value);
        if(Key==TEXT("damage")&&Value<0)return Count(-Value);
        return Key==TEXT("speed")?Decimal(Value):Count(Value);
    }
    FString TrainingReason(const FString& Id)const
    {
        using namespace BYMUI;
        if(!SelectedHatcheryState())return ViewingOwnInferno()?TEXT("Complete an Incubator to begin hatching monsters."):TEXT("Complete a Hatchery to begin hatching monsters.");
        const auto O=HatcheryTrainOption(Id);
        if(!Bool(O,TEXT("canTrain")))return String(O,TEXT("reason"),ViewingOwnInferno()?TEXT("This Incubator cannot queue this monster."):TEXT("This Hatchery cannot queue this monster."));
        const int32 N=PC.IsValid()?PC->SelectedMonsterCount:1;
        const int32 Max=static_cast<int32>(Number(O,TEXT("maxTrainCount")));
        return N>Max?(ViewingOwnInferno()?TEXT("This Incubator can currently queue up to "):TEXT("This Hatchery can currently queue up to "))+Count(Max)+TEXT(" of this monster."):FString();
    }
    TSharedRef<SWidget> MonsterStatsTable(const FString& Id,bool Compare)
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Rows=SNew(SVerticalBox);
        if(Compare)
            Rows->AddSlot().AutoHeight().Padding(0,0,0,5)
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Text(TEXT("Monster stats"),11,Ink,true)]
                    +SHorizontalBox::Slot().FillWidth(.8f)[Text(TEXT("Before"),11,Ink,true)]
                    +SHorizontalBox::Slot().FillWidth(.8f)[Text(TEXT("After"),11,Green,true)]];
        const TCHAR* Keys[]={TEXT("hp"),TEXT("damage"),TEXT("speed"),TEXT("goo"),TEXT("housing"),TEXT("time")};
        const TCHAR* Labels[]={TEXT("Health"),TEXT("Damage"),TEXT("Speed"),TEXT("Goo cost"),TEXT("Housing"),TEXT("Hatch time")};
        for(int32 I=0;I<6;++I)
        {
            const FString Key=Keys[I];TSharedRef<SHorizontalBox> Row=SNew(SHorizontalBox);
            const bool Healing=I==1&&Number(MonsterStats(Id),TEXT("damage"))<0;
            const TSharedRef<SWidget> Label=Text(Healing?TEXT("Healing"):I==3&&ViewingOwnInferno()?TEXT("Magma cost"):Labels[I],11,Muted);
            const TSharedRef<SWidget> Value=LiveText([this,Id,Key](){return MonsterStatValue(Id,Key);},11,Ink);
            Row->AddSlot().FillWidth(1)[Label];Row->AddSlot().FillWidth(.8f)[Value];
            if(Healing){RecordLayoutProbe(TEXT("HealingLabel"),Label);RecordLayoutProbe(TEXT("HealingValue"),Value);}
            if(Compare)Row->AddSlot().FillWidth(.8f)[LiveText([this,Id,Key](){return MonsterStatValue(Id,Key,true);},11,Green)];
            Rows->AddSlot().AutoHeight().Padding(0,3)[Row];
        }
        return Rows;
    }
    TSharedRef<SWidget> MonsterDetails()
    {
        using namespace BYMUI;const FString Id=InspectedMonster;const auto M=MonsterDefinition(Id);
        const float DetailWrap=ArmyTab==0?840.f:ArmyTab==1?550.f:780.f;
        TSharedRef<SVerticalBox> Body=SNew(SVerticalBox);
        if(!M){Body->AddSlot().AutoHeight()[Text(TEXT("Monster information is loading..."),12,BYMUI::Ink,false,DetailWrap)];return Body;}
        Body->AddSlot().AutoHeight().Padding(0,0,0,6)
            [LiveText([this,Id](){return MonsterName(Id)+TEXT("   ")+MonsterState(Id);},16,Ink,true,DetailWrap)];
        TSharedRef<SHorizontalBox> Info=SNew(SHorizontalBox);
        const FString Portrait=MonsterArt(M,true);
        Info->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0,0,14,0)[Image(Portrait,165,150)];
        Info->AddSlot().FillWidth(1).VAlign(VAlign_Top)[MonsterStatsTable(Id,ArmyTab==2)];
        Body->AddSlot().AutoHeight()[Info];
        Body->AddSlot().AutoHeight().Padding(0,7)[Text(PlainText(String(M,TEXT("descriptionPlain"),String(M,TEXT("description")))),10,Muted,false,DetailWrap)];
        if(ArmyTab==0)
        {
            Body->AddSlot().AutoHeight().Padding(0,0,0,5)[LiveText([this,Id]()
            {
                const auto Stats=MonsterStats(Id);const int32 N=PC.IsValid()?PC->SelectedMonsterCount:1;
                return TEXT("Ready: ")+Count(Number(Object(Home(),TEXT("army")),*Id))+TEXT("   Batch: ")
                    +Count(Number(Stats,TEXT("goo"))*N)+(ViewingOwnInferno()?TEXT(" Magma / "):TEXT(" Goo / "))+Count(Number(Stats,TEXT("housing"))*N)
                    +TEXT(" housing / ")+Duration(Number(Stats,TEXT("time"))*N);
            },11,Green,true,DetailWrap)];
            TSharedRef<SHorizontalBox> Train=SNew(SHorizontalBox);
            Train->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Text(TEXT("Quantity"),11)];
            Train->AddSlot().AutoWidth().Padding(0,0,10,0)
                [SNew(SBox).WidthOverride(72)[SNew(SSpinBox<int32>).MinValue(1).MaxValue(100)
                    .Value_Lambda([this](){return PC.IsValid()?PC->SelectedMonsterCount:1;})
                    .OnValueChanged_Lambda([this](int32 N){if(PC.IsValid())PC->SelectedMonsterCount=N;})]];
            Train->AddSlot().FillWidth(1)[Button(TEXT("Train"),[this,Id]()
            {
                if(!PC.IsValid())return;TSharedRef<FJsonObject> R=MakeShared<FJsonObject>();
                R->SetStringField(TEXT("type"),Id);R->SetNumberField(TEXT("count"),PC->SelectedMonsterCount);
                R->SetStringField(TEXT("building"),SelectedHatchery);Command(TEXT("train"),R);
            },[this,Id](){return ViewingOwnYard()&&!Battle()&&BYMUI::Bool(HatcheryTrainOption(Id),TEXT("canTrain"))&&TrainingReason(Id).IsEmpty();})];
            Train->AddSlot().AutoWidth().Padding(8,0,0,0)
                [SNew(SBox).Visibility_Lambda([this,Id](){return Bool(MonsterOption(Id),TEXT("unlocked"))?EVisibility::Collapsed:EVisibility::Visible;})
                    [Button(ViewingOwnInferno()?TEXT("Open Strongbox"):TEXT("Open Locker"),[this,Id](){ShowArmy(1,Id);})]];
            Body->AddSlot().AutoHeight()[Train];
            Body->AddSlot().AutoHeight().Padding(0,5)[LiveText([this,Id](){return TrainingReason(Id);},11,Red,false,DetailWrap)];
        }
        else
        {
            const bool Research=ArmyTab==2;
            Body->AddSlot().AutoHeight().Padding(0,0,0,5)[LiveText([this,Id,Research]()
            {
                const auto O=MonsterOption(Id);
                if(Research&&!Bool(O,TEXT("unlocked")))return FString(ViewingOwnInferno()?TEXT("Unlock this monster in the Strongbox first."):TEXT("Unlock this monster in the Monster Locker first."));
                if(Research&&Number(O,TEXT("level"))>=Number(O,TEXT("maxLevel"),1))return FString(TEXT("Maximum monster level reached."));
                if(!Research&&Bool(O,TEXT("unlocked")))return FString(ViewingOwnInferno()?TEXT("This monster is unlocked and can be trained in your Incubator."):TEXT("This monster is unlocked and can be trained in your Hatchery."));
                FString Result=Count(Number(O,Research?TEXT("researchCost"):TEXT("unlockCost")))+(ViewingOwnInferno()?TEXT(" Sulfur   "):TEXT(" Putty   "))
                    +Duration(Number(O,Research?TEXT("researchSeconds"):TEXT("unlockSeconds")));
                const double Required=Number(O,Research?TEXT("requiredAcademyLevel"):TEXT("requiredLockerLevel"));
                if(Required>0)Result+=Research?TEXT("   Academy Level ")+Count(Required):(ViewingOwnInferno()?TEXT("   Strongbox Level "):TEXT("   Locker Level "))+Count(Required);
                return Result;
            },11,Ink,true,DetailWrap)];
            Body->AddSlot().AutoHeight().Padding(0,3)[LiveText([this,Id,Research]()
            {
                const auto O=MonsterOption(Id);const double End=Number(O,Research?TEXT("researchReadyAt"):TEXT("unlockReadyAt"));
                if(End>0)return End>ServerNow()?TEXT("Completes in ")+Duration(End-ServerNow()):FString(TEXT("Finishing..."));
                return String(O,Research?TEXT("researchReason"):TEXT("unlockReason"));
            },11,Red,false,DetailWrap)];
            TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
            Actions->AddSlot().FillWidth(1)
                [SNew(SBox).Visibility_Lambda([this,Id,Research]()
                    {
                        const auto O=MonsterOption(Id);
                        return Number(O,Research?TEXT("researchReadyAt"):TEXT("unlockReadyAt"))>0
                            ||(Research?!Bool(O,TEXT("unlocked")):Bool(O,TEXT("unlocked")))?EVisibility::Collapsed:EVisibility::Visible;
                    })
                    [Button(Research?TEXT("Start research"):TEXT("Unlock monster"),[this,Id,Research](){MonsterCommand(Research?TEXT("research"):TEXT("unlock"),Id);},
                        [this,Id,Research](){return ViewingOwnYard()&&!Battle()&&Bool(MonsterOption(Id),Research?TEXT("canResearch"):TEXT("canUnlock"));})]];
            Actions->AddSlot().FillWidth(1)
                [SNew(SBox).Visibility_Lambda([this,Id,Research](){return Number(MonsterOption(Id),Research?TEXT("researchReadyAt"):TEXT("unlockReadyAt"))>0?EVisibility::Visible:EVisibility::Collapsed;})
                    [Button(Research?TEXT("Cancel research"):TEXT("Cancel unlock"),[this,Id,Research](){MonsterCommand(Research?TEXT("cancelResearch"):TEXT("cancelUnlock"),Id);},
                        [this,Id,Research](){return ViewingOwnYard()&&!Battle()&&Number(MonsterOption(Id),Research?TEXT("researchReadyAt"):TEXT("unlockReadyAt"))>ServerNow();})]];
            Body->AddSlot().AutoHeight().Padding(0,5)[Actions];
            Body->AddSlot().AutoHeight()
                [SNew(SBox).Visibility_Lambda([this,Id,Research]()
                    {return (Research?!Bool(MonsterOption(Id),TEXT("unlocked")):Bool(MonsterOption(Id),TEXT("unlocked")))?EVisibility::Visible:EVisibility::Collapsed;})
                    [Button(Research?TEXT("Open Monster Locker"):TEXT("Open Hatchery"),[this,Id,Research](){ShowArmy(Research?1:0,Id);})]];
            Body->AddSlot().AutoHeight()[LiveText([this,Id,Research]()
            {
                return Number(MonsterOption(Id),Research?TEXT("researchReadyAt"):TEXT("unlockReadyAt"))>0
                    ?FString(TEXT("Canceling returns the Putty spent, up to your storage capacity. Progress is lost.")):FString();
            },10,Muted,false,DetailWrap)];
        }
        return SNew(SScrollBox)+SScrollBox::Slot()[Body];
    }
    void SelectMonster(const FString& Id)
    {
        InspectedMonster=Id;
        if(MonsterDetailsHost)MonsterDetailsHost->SetContent(MonsterDetails());
    }
    FString MonsterWorkSummary()const
    {
        using namespace BYMUI;TArray<FString> Work;
        const auto Unlock=Object(Home(),TEXT("monsterUnlock"));
        const FString UnlockType=String(Unlock,TEXT("type"));
        if(!UnlockType.IsEmpty())
        {
            const double Remaining=Number(Unlock,TEXT("readyAt"))-ServerNow();
            Work.Add(TEXT("Unlocking ")+MonsterName(UnlockType)+TEXT(": ")+(Remaining>0?Duration(Remaining):TEXT("finishing...")));
        }
        for(const auto& V:Array(Home(),TEXT("monsterResearch")))
        {
            if(!V.IsValid()||V->Type!=EJson::Object)continue;
            const auto Q=V->AsObject();const double Remaining=Number(Q,TEXT("readyAt"))-ServerNow();
            Work.Add(TEXT("Researching ")+MonsterName(String(Q,TEXT("type")))+TEXT(" Level ")+Count(Number(Q,TEXT("toLevel")))
                +TEXT(": ")+(Remaining>0?Duration(Remaining):TEXT("finishing...")));
        }
        return Work.IsEmpty()?(ViewingOwnInferno()?TEXT("Unlock Inferno monsters in the Strongbox and improve their levels at the Infernal Academy."):TEXT("Unlock new monsters in the Locker and improve their levels at the Academy.")):FString::Join(Work,TEXT("\n"));
    }
    FString HatcheryTitle(const FString& Id)const
    {
        using namespace BYMUI;int32 Index=0;
        for(const auto& Value:Array(Home(),TEXT("hatcheries")))
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            ++Index;const auto H=Value->AsObject();
            if(String(H,TEXT("building"))==Id)
                return (ViewingOwnInferno()?TEXT("Incubator "):TEXT("Hatchery "))+Count(Index)+TEXT(" - Level ")+Count(Number(H,TEXT("level")));
        }
        return ViewingOwnInferno()?TEXT("Incubator"):TEXT("Hatchery");
    }
    FString HatcheryStatus(const FString& Id)const
    {
        using namespace BYMUI;const auto H=Hatchery(Id);
        if(!H)return ViewingOwnInferno()?TEXT("Complete an Incubator to begin production."):TEXT("Complete a Hatchery to begin production.");
        const FString State=String(H,TEXT("state"));
        if(State==TEXT("housing_full"))return ViewingOwnInferno()?TEXT("Hatched monster is waiting for room in a Compound."):TEXT("Hatched monster is waiting for room in Housing.");
        const FString Reason=String(H,TEXT("pauseReason"));
        if(!Reason.IsEmpty())return Reason;
        if(State==TEXT("hatching"))return TEXT("Hatching");
        if(State==TEXT("idle"))return TEXT("Ready to hatch monsters");
        if(State==TEXT("damaged"))return ViewingOwnInferno()?TEXT("Paused - repair this Incubator to at least half health."):TEXT("Paused - repair this Hatchery to at least half health.");
        if(State==TEXT("upgrading"))return ViewingOwnInferno()?TEXT("Paused while this Incubator upgrades."):TEXT("Paused while this Hatchery upgrades.");
        if(State==TEXT("construction"))return ViewingOwnInferno()?TEXT("This Incubator is still under construction."):TEXT("This Hatchery is still under construction.");
        if(State==TEXT("repairing"))return ViewingOwnInferno()?TEXT("Hatching is paused while repairs restore this Incubator."):TEXT("Hatching is paused while repairs restore this Hatchery.");
        return TEXT("Waiting for the next host update");
    }
    TSharedPtr<FJsonObject> HatcheryEntry(const FString& BuildingId,const FString& EntryId,bool Active)const
    {
        using namespace BYMUI;const auto H=Hatchery(BuildingId);
        if(Active)
        {
            const auto A=Object(H,TEXT("active"));
            return String(A,TEXT("id"))==EntryId?A:nullptr;
        }
        for(const auto& Value:Array(H,TEXT("queue")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&String(Value->AsObject(),TEXT("id"))==EntryId)return Value->AsObject();
        return nullptr;
    }
    void CancelHatcheryEntry(const FString& BuildingId,const FString& EntryId,bool Active)
    {
        const auto Entry=HatcheryEntry(BuildingId,EntryId,Active);
        if(!Entry)return;
        TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
        Request->SetStringField(TEXT("building"),BuildingId);Request->SetStringField(TEXT("entry"),EntryId);
        Request->SetNumberField(TEXT("expectedCount"),BYMUI::Number(Entry,TEXT("count"),Active?1:0));
        Command(TEXT("cancelTraining"),Request);
    }
    TSharedRef<SWidget> HatcherySelector()
    {
        using namespace BYMUI;TSharedRef<SHorizontalBox> Choices=SNew(SHorizontalBox);
        for(const auto& Value:Array(Home(),TEXT("hatcheries")))
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const FString Id=String(Value->AsObject(),TEXT("building"));
            if(Id.IsEmpty())continue;
            Choices->AddSlot().FillWidth(1).Padding(2,0)
                [Button((SelectedHatchery==Id?TEXT("[ "):TEXT(""))+HatcheryTitle(Id)+(SelectedHatchery==Id?TEXT(" ]"):TEXT("")),
                    [this,Id](){SelectedHatchery=Id;bRefreshPopup=true;})];
        }
        return SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Choices]
            +SVerticalBox::Slot().AutoHeight().Padding(3,4,3,7)
                [LiveText([this](){return HatcheryStatus(SelectedHatchery);},10,Muted,false,840)];
    }
    TSharedRef<SWidget> HatcheryQueueCard(const FString& BuildingId,const TSharedPtr<FJsonObject>& Entry,bool Active)
    {
        using namespace BYMUI;const FString EntryId=String(Entry,TEXT("id")),Type=String(Entry,TEXT("type"));
        TSharedRef<SVerticalBox> Card=SNew(SVerticalBox);
        Card->AddSlot().AutoHeight().HAlign(HAlign_Center)
            [SNew(SBox).HeightOverride(40).Clipping(EWidgetClipping::ClipToBounds).ToolTipText(FText::FromString(MonsterName(Type)))
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)[Image(MonsterArt(MonsterDefinition(Type),false),35,32)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [LiveText([this,BuildingId,EntryId,Type,Active]()
                    {
                        const auto Item=HatcheryEntry(BuildingId,EntryId,Active);
                        return MonsterName(Type)+(Active?FString():TEXT(" x")+Count(Number(Item,TEXT("count"))));
                    },10,Ink,true,100)]]];
        Card->AddSlot().AutoHeight().Padding(0,3)[LiveText([this,BuildingId,EntryId,Active]()
        {
            const auto Item=HatcheryEntry(BuildingId,EntryId,Active);
            if(!Item)return FString(TEXT("Updating..."));
            if(!Active)return FString(TEXT("Waiting"));
            const auto H=Hatchery(BuildingId);const FString State=String(H,TEXT("state"));
            if(State==TEXT("housing_full"))return FString(TEXT("Ready - Housing full"));
            const double End=Number(Item,TEXT("readyAt"));
            const double Remaining=End>0?FMath::Max(0.,End-ServerNow()):Number(Item,TEXT("wallRemaining"),Number(Item,TEXT("remaining")));
            return End>0?(Remaining>0?Duration(Remaining):FString(TEXT("Finishing..."))):TEXT("Paused: ")+Duration(Remaining);
        },10,Active?Green:Muted,false,140)];
        Card->AddSlot().AutoHeight()
            [Button(Active?TEXT("Cancel"):TEXT("Remove 1"),[this,BuildingId,EntryId,Active](){CancelHatcheryEntry(BuildingId,EntryId,Active);},
                [this,BuildingId,EntryId,Active](){return ViewingOwnYard()&&!Battle()&&!BYMUI::Bool(Home(),TEXT("underAttack"))&&HatcheryEntry(BuildingId,EntryId,Active).IsValid();})];
        Card->AddSlot().AutoHeight().Padding(0,3,0,0)[LiveText([this,BuildingId,EntryId,Active]()
        {return TEXT("Refund: ")+Count(Number(HatcheryEntry(BuildingId,EntryId,Active),TEXT("refundGoo")))+(ViewingOwnInferno()?TEXT(" Magma"):TEXT(" Goo"));},9,Muted,false,140)];
        return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Active?FLinearColor(.77f,.77f,.52f,1):Paper).Padding(7)
            [SNew(SBox).WidthOverride(140)[Card]];
    }
    TSharedRef<SWidget> HatcheryQueue()
    {
        using namespace BYMUI;const FString Id=SelectedHatchery;const auto H=SelectedHatcheryState();
        TSharedRef<SVerticalBox> Queue=SNew(SVerticalBox);
        Queue->AddSlot().AutoHeight().Padding(0,0,0,4)[LiveText([this,Id]()
        {
            const auto Current=Hatchery(Id);
            return TEXT("Hatching queue   ")+Count(Array(Current,TEXT("queue")).Num())+TEXT(" / ")
                +Count(Number(Current,TEXT("queueCapacity")))+TEXT(" waiting groups   (up to ")
                +Count(Number(Current,TEXT("groupCapacity"),20))+TEXT(" per group)");
        },11,Ink,true,840)];
        const auto Active=Object(H,TEXT("active"));const auto Waiting=Array(H,TEXT("queue"));
        if(String(Active,TEXT("id")).IsEmpty()&&Waiting.IsEmpty())
            Queue->AddSlot().AutoHeight().Padding(0,2)[Text(TEXT("No monsters queued. Choose an unlocked monster and Train. Housing is checked when each monster finishes hatching."),10,Muted,false,840)];
        else
        {
            TSharedRef<SHorizontalBox> Cards=SNew(SHorizontalBox);
            if(!String(Active,TEXT("id")).IsEmpty())Cards->AddSlot().AutoWidth().Padding(0,0,6,0)[HatcheryQueueCard(Id,Active,true)];
            for(const auto& Value:Waiting)
                if(Value.IsValid()&&Value->Type==EJson::Object)Cards->AddSlot().AutoWidth().Padding(0,0,6,0)[HatcheryQueueCard(Id,Value->AsObject(),false)];
            Queue->AddSlot().AutoHeight()[SNew(SScrollBox).Orientation(Orient_Horizontal)+SScrollBox::Slot()[Cards]];
            Queue->AddSlot().AutoHeight().Padding(0,3)[Text(ViewingOwnInferno()?TEXT("Cancel returns one monster's current Magma cost, limited by available storage."):TEXT("Cancel returns one monster's current Goo cost, limited by available storage."),9,Muted,false,840)];
        }
        return Queue;
    }

    // All eligibility, food and prices below come from the current host quote.
    // Local source metadata supplies artwork/descriptions only.
    TSharedPtr<FJsonObject> Champions()const{return BYMUI::Object(Snapshot,TEXT("champions"));}
    TSharedPtr<FJsonObject> Champion(const FString& Id)const
    {
        using namespace BYMUI;const auto Active=Object(Champions(),TEXT("active"));
        if(Active&&String(Active,TEXT("id"))==Id)return Active;
        for(const auto& Value:Array(Champions(),TEXT("frozen")))
            if(Value&&Value->Type==EJson::Object&&String(Value->AsObject(),TEXT("id"))==Id)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> ChampionChoice(const FString& Type)const
    {
        for(const auto& Value:BYMUI::Array(Champions(),TEXT("choices")))
            if(Value&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("type"))==Type)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> ChampionDefinition(const FString& Type)const
    {
        for(const auto& Value:BYMUI::Array(Champions(),TEXT("definitions")))
            if(Value&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("id"))==Type)return Value->AsObject();
        return nullptr;
    }
    TSharedPtr<FJsonObject> ChampionAction(const FString& Key,const FString& Id)const
    {
        return Key==TEXT("raise")?BYMUI::Object(ChampionChoice(Id),TEXT("raise"))
            :BYMUI::Object(BYMUI::Object(Champion(Id),TEXT("actions")),*Key);
    }
    bool ChampionActionAvailable(const FString& Key,const FString& Id)const
    {
        return Idle()&&ViewingHome()&&!Battle()&&BYMUI::Bool(ChampionAction(Key,Id),TEXT("allowed"));
    }
    FString ChampionPortrait(const FString& Type,int32 Level,bool Small=false)const
    {
        if(Type!=TEXT("G1")&&Type!=TEXT("G2")&&Type!=TEXT("G3")&&Type!=TEXT("G4"))return TEXT("monsters/G5_L6-150.png");
        return FString(TEXT("monsters/"))+Type+TEXT("_L")
            +FString::FromInt(FMath::Clamp(Level,1,Type==TEXT("G4")?7:6))+(Small?TEXT("-150.png"):TEXT("-250.png"));
    }
    FString ChampionName(const FString& Id)const
    {
        const auto State=Champion(Id);return BYMUI::String(State,TEXT("name"),BYMUI::String(ChampionChoice(Id),TEXT("name"),Id));
    }
    FString ChampionActionLabel(const FString& Key)const
    {
        if(Key==TEXT("raise"))return TEXT("Raise champion");
        if(Key==TEXT("feed"))return TEXT("Feed now");
        if(Key==TEXT("feedShiny"))return TEXT("Instant feed");
        if(Key==TEXT("evolve"))return TEXT("Instant evolve");
        if(Key==TEXT("heal"))return TEXT("Heal now");
        if(Key==TEXT("rename"))return TEXT("Rename");
        if(Key==TEXT("freeze"))return TEXT("Freeze");
        if(Key==TEXT("thaw"))return TEXT("Thaw");
        if(Key==TEXT("release"))return TEXT("Juice champion");
        return TEXT("Champion");
    }
    FString ChampionFoodText(const TSharedPtr<FJsonObject>& Action)const
    {
        TArray<FString> Parts;const auto Food=BYMUI::Object(Action,TEXT("feeds"));
        if(Food)for(const auto& Pair:Food->Values)
            if(Pair.Value&&Pair.Value->Type==EJson::Number&&Pair.Value->AsNumber()>0)
                Parts.Add(BYMUI::Count(Pair.Value->AsNumber())+TEXT(" ")+MonsterName(FString(*Pair.Key)));
        return Parts.IsEmpty()?FString(TEXT("No monsters required")):FString::Join(Parts,TEXT(" + "));
    }
    FString ChampionClock(const FString& Id)const
    {
        using namespace BYMUI;const auto State=Champion(Id);if(!State)return FString();
        if(Bool(State,TEXT("frozen")))return TEXT("Frozen in the Champion Chamber");
        const double Remaining=Number(State,TEXT("feedReadyAt"))-ServerNow();
        return Remaining>0?TEXT("Next feed in ")+Duration(Remaining):FString(TEXT("Ready to feed"));
    }
    void ShowChampions(int32 Page=0)
    {
        if(!ViewingHome()||Battle())return;
        const auto Active=BYMUI::Object(Champions(),TEXT("active"));
        if(!Champion(SelectedChampion))SelectedChampion=BYMUI::String(Active,TEXT("id"));
        ChampionPage=FMath::Clamp(Page,0,3);if(ChampionPage<2&&!Champion(SelectedChampion))ChampionPage=3;
        ShowPopup(TEXT("Champions"));
    }
    void ShowChampionBuilding(bool Chamber)
    {
        if(!ViewingHome()||Battle())return;
        const int32 Type=Chamber?119:114;
        for(const auto& Value:BYMUI::Array(Home(),TEXT("buildings")))
            if(Value&&Value->Type==EJson::Object&&BYMUI::Number(Value->AsObject(),TEXT("type"))==Type)
            {SelectedBuilding=BYMUI::String(Value->AsObject(),TEXT("id"));if(PC.IsValid())PC->SelectedBuilding=SelectedBuilding;ShowPopup(TEXT("Building"));return;}
        SelectBuildingBlueprint(Type);
    }
    void PrepareChampionAction(const FString& Key,const FString& Id)
    {
        using namespace BYMUI;if(!ChampionActionAvailable(Key,Id))return;
        const auto Action=ChampionAction(Key,Id);if(!Object(Action,TEXT("payload")))return;
        ChampionQuote=Parse(Json(Action.ToSharedRef()));ChampionQuoteKey=Key;ChampionQuoteTarget=Id;
        ChampionReturnPage=ChampionPage;
        if(Key==TEXT("rename")){ChampionRenameDraft=ChampionName(Id);ShowPopup(TEXT("ChampionRename"));}
        else ShowPopup(TEXT("ChampionConfirm"));
    }
    bool ChampionQuoteCurrent()const
    {
        using namespace BYMUI;if(!ChampionQuote||!ChampionActionAvailable(ChampionQuoteKey,ChampionQuoteTarget))return false;
        const auto Current=ChampionAction(ChampionQuoteKey,ChampionQuoteTarget),Captured=Object(ChampionQuote,TEXT("payload")),Live=Object(Current,TEXT("payload"));
        if(!Captured||!Live||String(ChampionQuote,TEXT("operation"))!=String(Current,TEXT("operation")))return false;
        if(Number(Captured,TEXT("revision"),-1)!=Number(Champions(),TEXT("revision"),-2))return false;
        for(const TCHAR* Field:{TEXT("revision"),TEXT("quoteShiny"),TEXT("feedReadyAt")})if(Number(Captured,Field,-1)!=Number(Live,Field,-1))return false;
        for(const TCHAR* Field:{TEXT("id"),TEXT("type"),TEXT("battle"),TEXT("battleId")})if(String(Captured,Field)!=String(Live,Field))return false;
        if(Bool(Captured,TEXT("paid"))!=Bool(Live,TEXT("paid"))||Number(ChampionQuote,TEXT("shiny"))!=Number(Current,TEXT("shiny")))return false;
        const auto OldFood=Object(ChampionQuote,TEXT("feeds")),NewFood=Object(Current,TEXT("feeds"));
        if(OldFood.IsValid()!=NewFood.IsValid())return false;
        if(OldFood)
        {
            if(OldFood->Values.Num()!=NewFood->Values.Num())return false;
            for(const auto& Pair:OldFood->Values)
                if(!Pair.Value||Pair.Value->Type!=EJson::Number||Pair.Value->AsNumber()!=Number(NewFood,*Pair.Key,-1))return false;
        }
        return true;
    }
    bool ChampionRenameValid()const
    {
        const FString Name=ChampionRenameDraft.TrimStartAndEnd();return Name.Len()<=12;
    }
    void ConfirmChampionAction()
    {
        using namespace BYMUI;if(!ChampionQuoteCurrent()||(ChampionQuoteKey==TEXT("rename")&&!ChampionRenameValid()))return;
        // Copy the complete captured host payload. Client artwork cannot grant,
        // discount or replace a champion; the server revalidates every field.
        const auto Payload=Object(ChampionQuote,TEXT("payload"));const auto Request=Parse(Json(Payload.ToSharedRef()));if(!Request)return;
        if(ChampionQuoteKey==TEXT("rename"))Request->SetStringField(TEXT("name"),ChampionRenameDraft.TrimStartAndEnd());
        Command(String(ChampionQuote,TEXT("operation")),Request.ToSharedRef());
    }
    FString ChampionTerms()const
    {
        using namespace BYMUI;const FString Name=ChampionName(ChampionQuoteTarget),Key=ChampionQuoteKey;
        FString Terms;
        if(Key==TEXT("raise"))Terms=TEXT("Raise ")+Name+TEXT(" at level 1. You may have one active champion. Raising this champion costs no resources or Shiny.");
        else if(Key==TEXT("release"))Terms=TEXT("Permanently juice ")+Name+TEXT(". This champion and its evolution progress will be lost. No resources are returned. This cannot be undone.");
        else if(Key==TEXT("freeze"))Terms=TEXT("Freeze ")+Name+TEXT(" in your Champion Chamber. Its level, name and progress are retained. A frozen champion cannot defend or invade.");
        else if(Key==TEXT("thaw"))Terms=TEXT("Thaw ")+Name+TEXT(" and make it your active champion. Your Cage must have room for it.");
        else if(Key==TEXT("heal"))Terms=TEXT("Restore ")+Name+TEXT(" to full health immediately.");
        else if(Key==TEXT("evolve"))Terms=TEXT("Complete the remaining evolution progress for ")+Name+TEXT(" immediately and advance it by one evolution stage.");
        else if(Key==TEXT("feed"))Terms=TEXT("Feed ")+Name+TEXT(" using trained monsters from your Housing. The listed monsters are consumed.\n")+ChampionFoodText(ChampionQuote)+TEXT(".");
        else if(Key==TEXT("feedShiny"))Terms=TEXT("Feed ")+Name+TEXT(" immediately with Shiny instead of trained monsters.");
        if(Number(ChampionQuote,TEXT("shiny"))>0)Terms+=TEXT("\nCost: ")+Count(Number(ChampionQuote,TEXT("shiny")))+TEXT(" Shiny.");
        return Terms;
    }
    TSharedRef<SWidget> ChampionActionButton(const FString& Key,const FString& Id)
    {
        const auto Control=Button(ChampionActionLabel(Key),[this,Key,Id](){PrepareChampionAction(Key,Id);},
            [this,Key,Id](){return ChampionActionAvailable(Key,Id);});
        RecordLayoutProbe(FName(*(TEXT("ChampionAction_")+Key+TEXT("_")+Id)),Control);
        return SNew(SBox).ToolTipText_Lambda([this,Key,Id](){const auto Action=ChampionAction(Key,Id);
            return FText::FromString(BYMUI::String(Action,TEXT("reason"))+(BYMUI::Number(Action,TEXT("shiny"))>0?TEXT("\n")+BYMUI::Count(BYMUI::Number(Action,TEXT("shiny")))+TEXT(" Shiny"):FString()));})[Control];
    }
    TSharedRef<SWidget> ChampionDialog()
    {
        using namespace BYMUI;const auto Selected=Champion(SelectedChampion);
        const FString Title=ChampionPage==2?TEXT("Champion Chamber"):ChampionPage==3?TEXT("Choose your Champion"):TEXT("Champion Cage");
        const auto Body=DialogBody(Title);const auto Tabs=SNew(SHorizontalBox);
        const TCHAR* Labels[]={TEXT("Stats"),TEXT("Evolution"),TEXT("Chamber"),TEXT("Champions")};
        for(int32 Page=0;Page<4;++Page)
        {
            const FString Label=Page==1&&Number(Selected,TEXT("level"))>=6?FString(TEXT("Daily Feed")):FString(Labels[Page]);
            const auto Tab=Button(ChampionPage==Page?TEXT("[ ")+Label+TEXT(" ]"):Label,[this,Page](){ShowChampions(Page);},
                [this,Page](){return ViewingHome()&&!Battle()&&(Page>=2||Champion(SelectedChampion).IsValid());});
            Tabs->AddSlot().FillWidth(1).Padding(2,0)[Tab];RecordLayoutProbe(FName(*(TEXT("ChampionTab_")+FString::FromInt(Page))),Tab);
        }
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[Tabs];
        const auto Details=SNew(SVerticalBox);
        if(ChampionPage==3)
        {
            Details->AddSlot().AutoHeight().Padding(4,4,4,10)[Text(TEXT("Choose one champion to protect your yard and lead your invasions. Freeze your active champion in the Chamber before raising a different type."),12,Ink,false,680)];
            for(const auto& Value:Array(Champions(),TEXT("choices")))
            {
                if(!Value||Value->Type!=EJson::Object)continue;const auto Choice=Value->AsObject();const FString Type=String(Choice,TEXT("type"));
                const auto Definition=ChampionDefinition(Type);const auto TextColumn=SNew(SVerticalBox);
                TextColumn->AddSlot().AutoHeight()[Text(String(Choice,TEXT("name"),Type),17,Ink,true,440)];
                TextColumn->AddSlot().AutoHeight().Padding(0,5)[Text(PlainText(String(Choice,TEXT("description"),String(Definition,TEXT("description")))),11,Ink,false,440)];
                TextColumn->AddSlot().AutoHeight().Padding(0,3)[LiveText([this,Type](){const auto ChoiceNow=ChampionChoice(Type);
                    return String(Object(ChoiceNow,TEXT("raise")),TEXT("reason"),String(ChoiceNow,TEXT("reason")));},11,Red,false,440)];
                TextColumn->AddSlot().AutoHeight().Padding(0,5)[ChampionActionButton(TEXT("raise"),Type)];
                const auto Row=SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [Image(String(Definition,TEXT("selectionTexture"),ChampionPortrait(Type,1)),180,165)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(14,3)[TextColumn];
                Details->AddSlot().AutoHeight().Padding(3,5)[Row];RecordLayoutProbe(FName(*(TEXT("ChampionChoice_")+Type)),Row);
            }
        }
        else if(ChampionPage==2)
        {
            Details->AddSlot().AutoHeight().Padding(4,4,4,10)[Text(TEXT("The Chamber preserves your frozen champions. Only one champion can be active; a frozen champion cannot fight or defend."),12,Ink,false,680)];
            TArray<TSharedPtr<FJsonObject>> Roster;const auto Active=Object(Champions(),TEXT("active"));if(Active)Roster.Add(Active);
            for(const auto& Value:Array(Champions(),TEXT("frozen")))if(Value&&Value->Type==EJson::Object)Roster.Add(Value->AsObject());
            if(Roster.IsEmpty())Details->AddSlot().AutoHeight().Padding(5,12)[Text(TEXT("Your Champion Chamber is empty. Raise a champion in your Cage first."),13,Muted,false,670)];
            for(const auto& State:Roster)
            {
                const FString Id=String(State,TEXT("id"));const bool Frozen=Bool(State,TEXT("frozen"));const auto Info=SNew(SVerticalBox);
                Info->AddSlot().AutoHeight()[LiveText([this,Id](){const auto C=Champion(Id);return ChampionName(Id)+TEXT(" — Level ")+Count(Number(C,TEXT("level")))+(Bool(C,TEXT("frozen"))?TEXT(" — Frozen"):TEXT(" — Active"));},14,Ink,true,500)];
                Info->AddSlot().AutoHeight().Padding(0,6)[LiveText([this,Id](){const auto C=Champion(Id);return TEXT("Health ")+Count(Number(C,TEXT("hp")))+TEXT(" / ")+Count(Number(C,TEXT("maxHp")));},11,Ink)];
                const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
                    [Button(TEXT("View champion"),[this,Id](){SelectedChampion=Id;ShowChampions(0);})]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(3,0)[ChampionActionButton(Frozen?TEXT("thaw"):TEXT("freeze"),Id)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(3,0,0,0)[ChampionActionButton(TEXT("release"),Id)];
                Info->AddSlot().AutoHeight()[Actions];const auto Row=SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth()[Image(ChampionPortrait(String(State,TEXT("type")),static_cast<int32>(Number(State,TEXT("level"))),true),115,115)]
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(10,5)[Info];
                Details->AddSlot().AutoHeight().Padding(3,5)[Row];RecordLayoutProbe(FName(*(TEXT("ChampionRoster_")+Id)),Row);
            }
        }
        else if(Selected)
        {
            const FString Id=SelectedChampion,Type=String(Selected,TEXT("type"));const int32 Level=static_cast<int32>(Number(Selected,TEXT("level"),1));
            Details->AddSlot().AutoHeight().Padding(5,3,5,10)[LiveText([this,Id](){const auto C=Champion(Id);return ChampionName(Id)+TEXT(" — Evolution stage ")+Count(Number(C,TEXT("level")))+TEXT(" / 6");},18,Ink,true,680)];
            if(ChampionPage==0)
            {
                const auto Stats=SNew(SVerticalBox);const auto Portrait=Image(ChampionPortrait(Type,Level),250,250);
                Stats->AddSlot().AutoHeight().Padding(0,4)[LiveText([this,Id](){const auto C=Champion(Id);return TEXT("Health ")+Count(Number(C,TEXT("hp")))+TEXT(" / ")+Count(Number(C,TEXT("maxHp")));},13,Ink,true,380)];
                Stats->AddSlot().AutoHeight().Padding(0,5)[LabProgressBar([this,Id](){const auto C=Champion(Id);return Number(C,TEXT("hp"))/FMath::Max(1.,Number(C,TEXT("maxHp")));},[](){return 0.;},360)];
                Stats->AddSlot().AutoHeight().Padding(0,7)[LiveText([this,Id](){const auto C=Champion(Id),StatsNow=Object(C,TEXT("stats"));return TEXT("Damage ")+Count(Number(StatsNow,TEXT("damage"),Number(C,TEXT("damage"))))+TEXT("\nSpeed ")+Decimal(Number(StatsNow,TEXT("speed"),Number(C,TEXT("speed"))))
                    +(Number(StatsNow,TEXT("buff"),Number(C,TEXT("buff")))>0?TEXT("\nBuff ")+Count(100.*Number(StatsNow,TEXT("buff"),Number(C,TEXT("buff"))))+TEXT("%"):FString());},13,Ink,false,380)];
                Stats->AddSlot().AutoHeight().Padding(0,5)[LiveText([this,Id](){return ChampionClock(Id);},11,Muted,false,380)];
                Stats->AddSlot().AutoHeight().Padding(0,5)[LiveText([this,Id](){const auto C=Champion(Id);return Number(C,TEXT("hp"))<Number(C,TEXT("maxHp"))?TEXT("Healing: ")+Duration(FMath::Max(0.,Number(C,TEXT("healReadyAt"))-ServerNow())):FString(TEXT("Fully healed"));},11,Green,false,380)];
                Stats->AddSlot().AutoHeight().Padding(0,5)[LiveText([this,Id](){const auto Action=ChampionAction(TEXT("heal"),Id);return Number(Action,TEXT("shiny"))>0?TEXT("Heal now: ")+Count(Number(Action,TEXT("shiny")))+TEXT(" Shiny"):String(Action,TEXT("reason"));},11,Muted,false,380)];
                Stats->AddSlot().AutoHeight().Padding(0,5)[ChampionActionButton(TEXT("heal"),Id)];
                Details->AddSlot().AutoHeight()[SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Portrait]+SHorizontalBox::Slot().FillWidth(1).Padding(18,0)[Stats]];
                RecordLayoutProbe(TEXT("ChampionPortrait"),Portrait);
                Details->AddSlot().AutoHeight().Padding(5,10)[Text(PlainText(String(ChampionDefinition(Type),TEXT("description"))),12,Ink,false,680)];
                Details->AddSlot().AutoHeight().Padding(0,8)[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[ChampionActionButton(TEXT("rename"),Id)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4,0)[ChampionActionButton(Bool(Selected,TEXT("frozen"))?TEXT("thaw"):TEXT("freeze"),Id)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[ChampionActionButton(TEXT("release"),Id)]];
            }
            else
            {
                const bool Maximum=Level>=6;const auto Portraits=SNew(SHorizontalBox);
                Portraits->AddSlot().FillWidth(1).HAlign(HAlign_Center)[Image(ChampionPortrait(Type,Level,true),150,150)];
                Portraits->AddSlot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(Maximum?TEXT("Daily bonus"):TEXT("Next evolution"),15,Ink,true,200)];
                Portraits->AddSlot().FillWidth(1).HAlign(HAlign_Center)[Image(Maximum?ChampionPortrait(Type,Level,true):TEXT("monsters/")+Type+TEXT("_L")+FString::FromInt(Level+1)+TEXT("-150G.png"),150,150)];
                Details->AddSlot().AutoHeight()[Portraits];RecordLayoutProbe(TEXT("ChampionEvolutionPortraits"),Portraits);
                Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this,Id,Maximum](){const auto C=Champion(Id);return Maximum?TEXT("Daily bonus ")+Count(Number(C,TEXT("bonus")))+TEXT(" / 3")
                    :TEXT("Feeds completed ")+Count(Number(C,TEXT("feeds")))+TEXT(" / ")+Count(Number(C,TEXT("feedRequired")));},14,Ink,true,680)];
                Details->AddSlot().AutoHeight().Padding(5,4)[LabProgressBar([this,Id,Maximum](){const auto C=Champion(Id);return Maximum?Number(C,TEXT("bonus"))/3.:Number(C,TEXT("feeds"))/FMath::Max(1.,Number(C,TEXT("feedRequired")));},[](){return 0.;},660)];
                Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this,Id](){return ChampionClock(Id);},13,Ink,true,680)];
                Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this,Id,Maximum](){const auto C=Champion(Id),Next=Object(C,TEXT("nextStats"));
                    if(Maximum)return Number(C,TEXT("starveAt"))>0?TEXT("Keep fed: bonus reduces after ")+Duration(FMath::Max(0.,Number(C,TEXT("starveAt"))-ServerNow())):FString();
                    return TEXT("Next stage: ")+Count(Number(Next,TEXT("maxHp")))+TEXT(" health   ")+Count(Number(Next,TEXT("damage")))+TEXT(" damage   ")+Decimal(Number(Next,TEXT("speed")))+TEXT(" speed")
                        +(Number(Next,TEXT("buff"))>0?TEXT("   ")+Count(100.*Number(Next,TEXT("buff")))+TEXT("% buff"):FString());},11,Muted,false,680)];
                if(Maximum)
                {
                    const auto BonusRow=SNew(SHorizontalBox);
                    for(const auto& Value:Array(ChampionDefinition(Type),TEXT("bonusLevels")))
                    {
                        if(!Value||Value->Type!=EJson::Object)continue;const auto Bonus=Value->AsObject();
                        const FString BonusText=TEXT("Day ")+Count(Number(Bonus,TEXT("level")))+TEXT("\n+")+Count(Number(Bonus,TEXT("health")))+TEXT(" health\n+")
                            +Count(Number(Bonus,TEXT("damage")))+TEXT(" damage\n+")+Decimal(Number(Bonus,TEXT("speed")))+TEXT(" speed")
                            +(Number(Bonus,TEXT("buffs"))>0?TEXT("\n+")+Count(100.*Number(Bonus,TEXT("buffs")))+TEXT("% buff"):FString());
                        BonusRow->AddSlot().FillWidth(1).Padding(6,4)[Text(BonusText,11,Ink,true,200)];
                    }
                    Details->AddSlot().AutoHeight().Padding(0,4)[BonusRow];RecordLayoutProbe(TEXT("ChampionDailyBonuses"),BonusRow);
                }
                Details->AddSlot().AutoHeight().Padding(5,8)[LiveText([this,Id](){return TEXT("Food: ")+ChampionFoodText(ChampionAction(TEXT("feed"),Id));},12,Ink,true,680)];
                const auto Food=Object(ChampionAction(TEXT("feed"),Id),TEXT("feeds"));
                if(Food)
                {
                    const auto FoodRow=SNew(SHorizontalBox);
                    for(const auto& Pair:Food->Values)
                    {
                        const FString FoodType(*Pair.Key);FoodRow->AddSlot().AutoWidth().Padding(8,2)[SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Image(MonsterArt(MonsterDefinition(FoodType),true),75,75)]
                            +SVerticalBox::Slot().AutoHeight()[LiveText([this,Id,FoodType](){return Count(Number(Object(ChampionAction(TEXT("feed"),Id),TEXT("feeds")),*FoodType))+TEXT(" ")+MonsterName(FoodType);},11,Ink,true,180)]];
                    }
                    Details->AddSlot().AutoHeight().HAlign(HAlign_Center)[FoodRow];
                }
                Details->AddSlot().AutoHeight().Padding(5,8)[Text(Maximum?TEXT("Feed each day to build up three daily bonuses. Keep your champion fed to preserve its bonus.")
                    :TEXT("Each feed advances evolution. Trained monsters used as food leave your Housing. Your champion can eat again when its feeding clock is ready."),11,Muted,false,680)];
                Details->AddSlot().AutoHeight().Padding(5,4)[LiveText([this,Id,Maximum](){return TEXT("Instant feed: ")+Count(Number(ChampionAction(TEXT("feedShiny"),Id),TEXT("shiny")))+TEXT(" Shiny")
                    +(Maximum?FString():TEXT("    Instant evolve: ")+Count(Number(ChampionAction(TEXT("evolve"),Id),TEXT("shiny")))+TEXT(" Shiny"));},11,Ink,true,680)];
                const auto Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[ChampionActionButton(TEXT("feed"),Id)]
                    +SHorizontalBox::Slot().FillWidth(1).Padding(4,0)[ChampionActionButton(TEXT("feedShiny"),Id)];
                if(!Maximum)Actions->AddSlot().FillWidth(1).Padding(4,0,0,0)[ChampionActionButton(TEXT("evolve"),Id)];
                Details->AddSlot().AutoHeight().Padding(0,8)[Actions];
                Details->AddSlot().AutoHeight().Padding(5,4)[LiveText([this,Id](){return String(ChampionAction(TEXT("feed"),Id),TEXT("reason"));},11,Red,false,680)];
            }
        }
        const auto Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];
        const auto Status=LiveText([this](){return !Idle()?FString(TEXT("Waiting for the host...")):String(Champions(),TEXT("reason"));},11,Red,false,680);
        Body->AddSlot().AutoHeight().Padding(5,8)[SNew(SBox).HeightOverride(34)[SNew(SScrollBox)+SScrollBox::Slot()[Status]]];
        const auto BuildingButton=Button(ChampionPage==2?TEXT("Chamber building"):TEXT("Cage building"),[this](){ShowChampionBuilding(ChampionPage==2);});
        const auto Done=Button(TEXT("Return to yard"),[this](){ClosePopup();});const auto Footer=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[BuildingButton]+SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Done];
        Body->AddSlot().AutoHeight()[Footer];RecordLayoutProbe(TEXT("ChampionScroll"),Scroll);RecordLayoutProbe(TEXT("ChampionStatus"),Status);
        RecordLayoutProbe(TEXT("ChampionFooter"),Footer);RecordLayoutProbe(TEXT("ChampionBuilding"),BuildingButton);RecordLayoutProbe(TEXT("ChampionDone"),Done);
        return Frame(Body,760,650);
    }
    TSharedRef<SWidget> ChampionConfirmationDialog()
    {
        using namespace BYMUI;const bool Rename=Popup==TEXT("ChampionRename");const auto Body=DialogBody(ChampionActionLabel(ChampionQuoteKey));const auto Details=SNew(SVerticalBox);
        const auto State=Champion(ChampionQuoteTarget);const FString Type=String(State,TEXT("type"),ChampionQuoteTarget);
        const auto Portrait=Image(ChampionPortrait(Type,static_cast<int32>(Number(State,TEXT("level"),1))),150,150);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,5,0,12)[Portrait];
        if(Rename)
        {
            Details->AddSlot().AutoHeight().Padding(5,8)[Text(TEXT("Give your champion a name of up to 12 characters. Leave it blank to restore its original name."),13,Ink,false,540)];
            const auto Entry=SAssignNew(ChampionRenameInput,SEditableTextBox).Font(Font(18)).Text(FText::FromString(ChampionRenameDraft))
                .IsEnabled_Lambda([this](){return Idle();}).OnTextChanged_Lambda([this](const FText& Value){ChampionRenameDraft=Value.ToString();});
            Details->AddSlot().AutoHeight().Padding(5,8)[Entry];RecordLayoutProbe(TEXT("ChampionRenameInput"),Entry);
            Details->AddSlot().AutoHeight().Padding(5,3)[LiveText([this](){return Count(ChampionRenameDraft.Len())+TEXT(" / 12 characters");},11,Muted)];
        }
        else
        {
            const auto Terms=Text(ChampionTerms(),13,Ink,false,540);Details->AddSlot().AutoHeight().Padding(5,8)[Terms];RecordLayoutProbe(TEXT("ChampionTerms"),Terms);
        }
        const auto Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];Body->AddSlot().FillHeight(1)[Scroll];
        const auto Status=LiveText([this,Rename](){return !Idle()?FString(TEXT("Waiting for the host...")):!ChampionQuoteCurrent()?FString(TEXT("This offer has changed. Go back to review the current champion and price."))
            :Rename&&!ChampionRenameValid()?FString(TEXT("Use no more than 12 characters, or leave the name blank.")):FString();},11,Red,false,540);
        Body->AddSlot().AutoHeight().Padding(5,8)[SNew(SBox).HeightOverride(46)[SNew(SScrollBox)+SScrollBox::Slot()[Status]]];
        const auto Back=Button(TEXT("Go back"),[this](){ShowChampions(ChampionReturnPage);});
        const auto Confirm=Button(Rename?TEXT("Save name"):ChampionActionLabel(ChampionQuoteKey),[this](){ConfirmChampionAction();},
            [this,Rename](){return ChampionQuoteCurrent()&&(!Rename||ChampionRenameValid());});
        const auto Footer=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Back]+SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
        Body->AddSlot().AutoHeight()[Footer];RecordLayoutProbe(TEXT("ChampionPortrait"),Portrait);RecordLayoutProbe(TEXT("ChampionScroll"),Scroll);
        RecordLayoutProbe(TEXT("ChampionStatus"),Status);RecordLayoutProbe(TEXT("ChampionFooter"),Footer);RecordLayoutProbe(TEXT("ChampionBack"),Back);RecordLayoutProbe(TEXT("ChampionConfirm"),Confirm);
        return Frame(Body,610,535);
    }
    bool ChampionRetreatAvailable(const FString& Id)const
    {return Idle()&&IsAttacking()&&BYMUI::Bool(ChampionAction(TEXT("retreat"),Id),TEXT("allowed"));}
    void RetreatChampion(const FString& Id)
    {
        using namespace BYMUI;if(!ChampionRetreatAvailable(Id))return;
        const auto Action=ChampionAction(TEXT("retreat"),Id),Payload=Object(Action,TEXT("payload"));
        if(!Payload||String(Action,TEXT("operation"))!=TEXT("championRetreat"))return;
        const auto Request=Parse(Json(Payload.ToSharedRef()));if(Request)Command(TEXT("championRetreat"),Request.ToSharedRef());
    }
    TSharedRef<SWidget> ChampionDeploymentEntry()
    {
        using namespace BYMUI;const auto Active=Object(Champions(),TEXT("active"));const FString Id=String(Active,TEXT("id"));
        const auto Entry=SNew(SVerticalBox);Entry->AddSlot().AutoHeight().Padding(0,0,0,3)[Text(TEXT("Champion"),15,White,true)];
        if(!Active){Entry->AddSlot().AutoHeight()[Text(TEXT("No active champion"),10,White,false,190)];return Entry;}
        const auto Deploy=SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(5)
            .IsEnabled_Lambda([this,Id](){return ChampionRetreatAvailable(Id)||(Idle()&&IsAttacking()&&BYMUI::Bool(ChampionAction(TEXT("deploy"),Id),TEXT("allowed")));})
            .OnClicked_Lambda([this,Id](){if(ChampionRetreatAvailable(Id))RetreatChampion(Id);else if(PC.IsValid()&&PC->SelectChampionForDeployment(Id))ClosePopup();return FReply::Handled();})
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Image(TEXT("monsters/")+String(Active,TEXT("type"))+TEXT("_L")+Count(Number(Active,TEXT("level")))+TEXT("-small.png"),48,48)]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0).VAlign(VAlign_Center)[LiveText([this,Id](){const auto C=Champion(Id);return (ChampionRetreatAvailable(Id)?TEXT("Retreat "):TEXT(""))+ChampionName(Id)+TEXT(" L")+Count(Number(C,TEXT("level")))
                    +TEXT("\n")+Count(Number(C,TEXT("hp")))+TEXT(" / ")+Count(Number(C,TEXT("maxHp")));},10,White,true,125)]];
        Entry->AddSlot().AutoHeight()[Deploy];Entry->AddSlot().AutoHeight().Padding(0,3,0,0)[LiveText([this,Id](){return PC.IsValid()&&PC->IsChampionDeploymentSelected()
            ?FString(TEXT("Champion selected: click the highlighted yard edge.")):ChampionRetreatAvailable(Id)?FString(TEXT("Withdraw your champion while the invasion continues.")):String(ChampionAction(TEXT("deploy"),Id),TEXT("reason"));},10,White,false,190)];
        RecordLayoutProbe(TEXT("ChampionDeploy"),Deploy);return Entry;
    }
    #include "BYMHUDChaos.inl"
    TSharedPtr<FJsonObject> Lab()const{return BYMUI::Object(Home(),TEXT("lab"));}
    TSharedPtr<FJsonObject> LabJob()const{return BYMUI::Object(Lab(),TEXT("job"));}
    TSharedPtr<FJsonObject> LabPower(const FString& Type)const
    {
        for(const auto& Value:BYMUI::Array(Lab(),TEXT("powers")))
            if(Value.IsValid()&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("type"))==Type)return Value->AsObject();
        return nullptr;
    }
    FString LabLabel(const TCHAR* Key,const FString& Fallback)const
    {
        const FString Label=BYMUI::PlainText(BYMUI::String(BYMUI::Object(Lab(),TEXT("ui")),Key));
        // Parameterized source labels are resolved at their call site. Never
        // expose raw translation placeholders as player-facing copy.
        return Label.IsEmpty()||Label.Contains(TEXT("{"))||Label.Contains(TEXT("#"))?Fallback:Label;
    }
    FString LabArt(const TCHAR* Role,const FString& Fallback)const
    {return BYMUI::String(BYMUI::Object(BYMUI::Object(Lab(),TEXT("presentation")),Role),TEXT("texture"),Fallback);}
    FString LabPowerName(const FString& Type)const
    {return BYMUI::PlainText(BYMUI::String(LabPower(Type),TEXT("name"),MonsterName(Type)));}
    FString LabDescription(const FString& Type)const
    {
        const auto Power=LabPower(Type);FString Text=BYMUI::PlainText(BYMUI::String(Power,BYMUI::Number(Power,TEXT("level"))>0?TEXT("upgradeDescription"):TEXT("description")));
        Text.ReplaceInline(TEXT("{v1}"),*BYMUI::Count(BYMUI::Number(Power,TEXT("targetLevel"))));
        Text.ReplaceInline(TEXT("{v2}"),*MonsterName(Type));
        return Text.Contains(TEXT("{"))||Text.Contains(TEXT("#"))?FString():Text;
    }
    bool LabActionAvailable(const FString& Operation)const
    {
        using namespace BYMUI;
        if(!Idle()||!ViewingHome()||Battle()||!Bool(Lab(),TEXT("canOpen")))return false;
        if(Operation==TEXT("labStart")||Operation==TEXT("labInstant"))
            return String(LabJob(),TEXT("id")).IsEmpty()&&Bool(LabPower(SelectedLabPower),Operation==TEXT("labStart")?TEXT("canStart"):TEXT("canInstant"));
        if(Operation==TEXT("labCancel")||Operation==TEXT("labFinish"))
            return !String(LabJob(),TEXT("id")).IsEmpty()&&Bool(LabJob(),Operation==TEXT("labCancel")?TEXT("canCancel"):TEXT("canFinish"));
        return false;
    }
    void ShowLab()
    {
        if(!ViewingHome()||Battle())return;
        const FString Active=BYMUI::String(LabJob(),TEXT("type"));
        if(!Active.IsEmpty())SelectedLabPower=Active;
        if(!LabPower(SelectedLabPower))
            for(const auto& Value:BYMUI::Array(Lab(),TEXT("powers")))if(Value&&Value->Type==EJson::Object)
            {SelectedLabPower=BYMUI::String(Value->AsObject(),TEXT("type"));break;}
        ShowPopup(TEXT("MonsterLab"));
    }
    void ShowLabBuilding()
    {
        if(!ViewingHome()||Battle())return;
        if(BYMUI::Bool(Lab(),TEXT("present")))
        {
            SelectedBuilding=BYMUI::String(Lab(),TEXT("building"));if(PC.IsValid())PC->SelectedBuilding=SelectedBuilding;
            ShowPopup(TEXT("Building"));
        }
        else {BuildGroup=2;BuildPage=1;ShowPopup(TEXT("Construction"));}
    }
    void SelectLabPower(const FString& Type)
    {
        if(!LabPower(Type)||!BYMUI::String(LabJob(),TEXT("id")).IsEmpty())return;
        SelectedLabPower=Type;bRefreshPopup=true;
    }
    void PrepareLabAction(const FString& Operation)
    {
        using namespace BYMUI;if(!LabActionAvailable(Operation))return;
        const auto Power=LabPower(SelectedLabPower),Job=LabJob();
        LabQuote=MakeShared<FJsonObject>();LabQuote->SetStringField(TEXT("operation"),Operation);
        LabQuote->SetStringField(TEXT("building"),String(Lab(),TEXT("building")));
        LabQuote->SetNumberField(TEXT("revision"),Number(Lab(),TEXT("revision")));
        if(Operation==TEXT("labStart")||Operation==TEXT("labInstant"))
        {
            LabQuote->SetStringField(TEXT("type"),SelectedLabPower);LabQuote->SetNumberField(TEXT("targetLevel"),Number(Power,TEXT("targetLevel")));
            LabQuote->SetNumberField(TEXT("fromLevel"),Number(Power,TEXT("level")));
            LabQuote->SetNumberField(TEXT("seconds"),Number(Power,TEXT("seconds")));
            LabQuote->SetNumberField(Operation==TEXT("labStart")?TEXT("maxPutty"):TEXT("maxPrice"),Number(Power,Operation==TEXT("labStart")?TEXT("putty"):TEXT("instantPrice")));
        }
        else
        {
            LabQuote->SetStringField(TEXT("job"),String(Job,TEXT("id")));LabQuote->SetStringField(TEXT("type"),String(Job,TEXT("type")));
            LabQuote->SetNumberField(TEXT("targetLevel"),Number(Job,TEXT("targetLevel")));
            LabQuote->SetNumberField(Operation==TEXT("labCancel")?TEXT("minRefund"):TEXT("maxPrice"),Number(Job,Operation==TEXT("labCancel")?TEXT("refundPutty"):TEXT("finishPrice")));
            if(Operation==TEXT("labCancel"))
            {
                LabQuote->SetNumberField(TEXT("puttyPaid"),Number(Job,TEXT("puttyPaid")));
                LabQuote->SetNumberField(TEXT("lostPutty"),FMath::Max(0.,Number(Job,TEXT("puttyPaid"))-Number(Job,TEXT("refundPutty"))));
            }
        }
        ShowPopup(TEXT("LabConfirm"));
    }
    bool LabQuoteCurrent()const
    {
        using namespace BYMUI;
        if(!LabQuote||!Idle()||!ViewingHome()||Battle()||!Bool(Lab(),TEXT("canOpen")))return false;
        if(String(LabQuote,TEXT("building"))!=String(Lab(),TEXT("building"))||Number(LabQuote,TEXT("revision"))!=Number(Lab(),TEXT("revision")))return false;
        const FString Operation=String(LabQuote,TEXT("operation"));
        if(Operation==TEXT("labStart")||Operation==TEXT("labInstant"))
        {
            const auto Power=LabPower(String(LabQuote,TEXT("type")));
            return String(LabJob(),TEXT("id")).IsEmpty()&&Number(Power,TEXT("level"))==Number(LabQuote,TEXT("fromLevel"))
                &&Number(Power,TEXT("targetLevel"))==Number(LabQuote,TEXT("targetLevel"))
                &&Bool(Power,Operation==TEXT("labStart")?TEXT("canStart"):TEXT("canInstant"))
                &&Number(Power,Operation==TEXT("labStart")?TEXT("putty"):TEXT("instantPrice"))<=Number(LabQuote,Operation==TEXT("labStart")?TEXT("maxPutty"):TEXT("maxPrice"));
        }
        const auto Job=LabJob();
        if(String(Job,TEXT("id"))!=String(LabQuote,TEXT("job"))||String(Job,TEXT("type"))!=String(LabQuote,TEXT("type"))
            ||Number(Job,TEXT("targetLevel"))!=Number(LabQuote,TEXT("targetLevel")))return false;
        if(Operation==TEXT("labCancel"))return Bool(Job,TEXT("canCancel"))&&Number(Job,TEXT("puttyPaid"))==Number(LabQuote,TEXT("puttyPaid"))&&Number(Job,TEXT("refundPutty"))>=Number(LabQuote,TEXT("minRefund"));
        if(Operation==TEXT("labFinish"))return Bool(Job,TEXT("canFinish"))&&Number(Job,TEXT("finishPrice"))<=Number(LabQuote,TEXT("maxPrice"));
        return false;
    }
    void ConfirmLabAction()
    {
        using namespace BYMUI;if(!LabQuoteCurrent())return;
        const FString Operation=String(LabQuote,TEXT("operation"));const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
        Request->SetStringField(TEXT("building"),String(LabQuote,TEXT("building")));Request->SetNumberField(TEXT("revision"),Number(LabQuote,TEXT("revision")));
        if(Operation==TEXT("labStart")||Operation==TEXT("labInstant"))
        {
            Request->SetStringField(TEXT("type"),String(LabQuote,TEXT("type")));Request->SetNumberField(TEXT("targetLevel"),Number(LabQuote,TEXT("targetLevel")));
            const TCHAR* Key=Operation==TEXT("labStart")?TEXT("maxPutty"):TEXT("maxPrice");Request->SetNumberField(Key,Number(LabQuote,Key));
        }
        else
        {
            Request->SetStringField(TEXT("job"),String(LabQuote,TEXT("job")));
            const TCHAR* Key=Operation==TEXT("labCancel")?TEXT("minRefund"):TEXT("maxPrice");Request->SetNumberField(Key,Number(LabQuote,Key));
        }
        Command(Operation,Request);
    }
    FString LabClock()const
    {
        using namespace BYMUI;const auto Job=LabJob();
        if(String(Job,TEXT("id")).IsEmpty())return LabLabel(TEXT("idle"),TEXT("Select an ability to research."));
        return LabPowerName(String(Job,TEXT("type")))+TEXT(" — Level ")+Count(Number(Job,TEXT("targetLevel")))
            +TEXT("\n")+Duration(FMath::Max(0.,Number(Job,TEXT("readyAt"))-ServerNow()));
    }
    TSharedRef<SWidget> LabProgressBar(TFunction<double()> Current,TFunction<double()> Next,float Width)
    {
        return SNew(SBox).WidthOverride(Width).HeightOverride(20).Visibility(EVisibility::HitTestInvisible)
            [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(LabArt(TEXT("progressTrack"),TEXT("source_client/shapes/1346.png"))))]
                +SOverlay::Slot().HAlign(HAlign_Left)
                    [SNew(SBox).WidthOverride_Lambda([Current,Next,Width](){return FOptionalSize(static_cast<float>(Width*FMath::Clamp(FMath::Max(Current(),Next()),0.,1.)));})
                        [SNew(SImage).Image(ImageBrush(LabArt(TEXT("progressNext"),TEXT("source_client/shapes/1433.png"))))]]
                +SOverlay::Slot().HAlign(HAlign_Left)
                    [SNew(SBox).WidthOverride_Lambda([Current,Width](){return FOptionalSize(static_cast<float>(Width*FMath::Clamp(Current(),0.,1.)));})
                        [SNew(SImage).Image(ImageBrush(LabArt(TEXT("progressFill"),TEXT("source_client/shapes/1577.png"))))]]];
    }
    TSharedRef<SWidget> LabLevelBar(const FString& Type)
    {
        return LabProgressBar([this,Type](){return BYMUI::Number(LabPower(Type),TEXT("level"))/3.;},
            [this,Type](){return BYMUI::Number(LabPower(Type),TEXT("targetLevel"))/3.;},420);
    }
    TSharedRef<SWidget> MonsterLabDialog()
    {
        using namespace BYMUI;
        const FString Active=String(LabJob(),TEXT("type"));if(!Active.IsEmpty())SelectedLabPower=Active;
        TSharedRef<SVerticalBox> Body=DialogBody(LabLabel(TEXT("title"),TEXT("Monster Lab")));
        TSharedRef<SScrollBox> List=SNew(SScrollBox).ScrollBarAlwaysVisible(true).ConsumeMouseWheel(EConsumeMouseWheel::Always);
        for(const auto& Value:Array(Lab(),TEXT("powers")))
        {
            if(!Value||Value->Type!=EJson::Object)continue;const auto Power=Value->AsObject();const FString Type=String(Power,TEXT("type"));
            const TSharedRef<SWidget> Name=LiveText([this,Type](){return LabPowerName(Type);},12,Ink,true,143);
            const TSharedRef<SWidget> Icon=Image(String(Power,TEXT("icon")),50,50);
            const TSharedRef<SWidget> Row=SNew(SBox).HeightOverride(64)
                [SNew(SBorder).BorderImage(ImageBrush(LabArt(TEXT("rowBackground"),TEXT("source_client/shapes/2521.png")))).Padding(2)
                    .BorderBackgroundColor_Lambda([this,Type](){return SelectedLabPower==Type?Gold:White;})
                    [SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(3).IsFocusable(false)
                        .IsEnabled_Lambda([this](){return Idle()&&String(LabJob(),TEXT("id")).IsEmpty();})
                        .OnClicked_Lambda([this,Type](){SelectLabPower(Type);return FReply::Handled();})
                        [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon]
                            +SHorizontalBox::Slot().FillWidth(1).Padding(7,0,0,0).VAlign(VAlign_Center)
                                [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Name]
                                    +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,0)
                                        [LiveText([this,Type](){return TEXT("Level ")+Count(Number(LabPower(Type),TEXT("level")))+TEXT(" / 3");},11,Muted)]]]]];
            List->AddSlot()[Row];RecordLayoutProbe(FName(*(TEXT("LabRow_")+Type)),Row);RecordLayoutProbe(FName(*(TEXT("LabName_")+Type)),Name);
        }
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        const auto Selected=LabPower(SelectedLabPower);
        const TSharedRef<SWidget> Portrait=Image(String(Selected,TEXT("portrait")),150,150);
        const TSharedRef<SWidget> Name=LiveText([this](){return LabPowerName(SelectedLabPower)+TEXT("\n")+MonsterName(SelectedLabPower);},17,Ink,true,420);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,4,0,8)[Portrait];
        Details->AddSlot().AutoHeight().Padding(0,0,0,8)[Name];
        Details->AddSlot().AutoHeight().Padding(0,0,0,12)[LiveText([this](){return LabDescription(SelectedLabPower);},12,Ink,false,420)];
        Details->AddSlot().AutoHeight().Padding(0,0,0,5)[LabLevelBar(SelectedLabPower)];
        Details->AddSlot().AutoHeight().Padding(0,0,0,10)[LiveText([this]()
        {
            const auto Power=LabPower(SelectedLabPower);return Number(Power,TEXT("level"))>=3?FString(TEXT("Fully powered up"))
                :TEXT("Next: Level ")+Count(Number(Power,TEXT("targetLevel")))+TEXT(" — requires Monster Lab Level ")
                    +Count(Number(Power,TEXT("requiredLabLevel")))+TEXT(" and ")+MonsterName(SelectedLabPower)+TEXT(" Level ")+Count(Number(Power,TEXT("requiredMonsterLevel")));
        },11,Muted,false,420)];
        Details->AddSlot().AutoHeight().Padding(0,0,0,8)[LiveText([this]()
        {
            if(!String(LabJob(),TEXT("id")).IsEmpty())return TEXT("Paid ")+Count(Number(LabJob(),TEXT("puttyPaid")))
                +TEXT(" Putty\nFinish now: ")+Count(Number(LabJob(),TEXT("finishPrice")))+TEXT(" Shiny");
            const auto Power=LabPower(SelectedLabPower);if(Number(Power,TEXT("level"))>=3)return FString();
            return Count(Number(Power,TEXT("putty")))+TEXT(" Putty  /  ")+Duration(Number(Power,TEXT("seconds")))
                +TEXT("\nInstant research: ")+Count(Number(Power,TEXT("instantPrice")))+TEXT(" Shiny");
        },12,Ink,true,420)];
        const TSharedRef<SScrollBox> DetailScroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        const TSharedRef<SWidget> DetailPanel=SNew(SBorder).BorderImage(ImageBrush(LabArt(TEXT("detailPanel"),TEXT("source_client/shapes/1710.png")))).Padding(12)[DetailScroll];
        Body->AddSlot().FillHeight(1)[SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(226)[List]]
            +SHorizontalBox::Slot().FillWidth(1).Padding(12,0,0,0)[DetailPanel]];
        const bool Working=!String(LabJob(),TEXT("id")).IsEmpty();
        const TSharedRef<SWidget> Clock=LiveText([this](){return LabClock();},12,Ink,true,Working?580.f:690.f);
        TSharedRef<SHorizontalBox> StatusPanel=SNew(SHorizontalBox);
        if(Working)
        {
            StatusPanel->AddSlot().AutoWidth().Padding(0,0,10,0)[Image(String(LabPower(String(LabJob(),TEXT("type"))),TEXT("status")),75,75)];
            TSharedRef<SVerticalBox> Progress=SNew(SVerticalBox);Progress->AddSlot().AutoHeight().Padding(0,0,0,8)[Clock];
            Progress->AddSlot().AutoHeight()[LabProgressBar([this]()
                {const auto Job=LabJob();const double Total=BYMUI::Number(Job,TEXT("readyAt"))-BYMUI::Number(Job,TEXT("startedAt"));
                    return Total>0.?1.-FMath::Max(0.,BYMUI::Number(Job,TEXT("readyAt"))-ServerNow())/Total:0.;},[](){return 0.;},580)];
            StatusPanel->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Progress];
        }
        else StatusPanel->AddSlot().FillWidth(1)[Clock];
        Body->AddSlot().AutoHeight().Padding(5,10,5,6)[StatusPanel];
        const TSharedRef<SWidget> Reason=LiveText([this]()
        {
            if(!Bool(Lab(),TEXT("canOpen")))return String(Lab(),TEXT("reason"));
            if(!String(LabJob(),TEXT("id")).IsEmpty())return String(LabJob(),TEXT("finishReason"));
            const auto Power=LabPower(SelectedLabPower);return String(Power,TEXT("startReason"));
        },11,Red,false,690);
        const TSharedRef<SScrollBox> ReasonScroll=SNew(SScrollBox)+SScrollBox::Slot()[Reason];
        Body->AddSlot().AutoHeight().Padding(5,0,5,6)[SNew(SBox).HeightOverride(46)[ReasonScroll]];
        TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
        const FString Primary=Working?TEXT("labFinish"):TEXT("labStart"),Secondary=Working?TEXT("labCancel"):TEXT("labInstant");
        const TSharedRef<SWidget> PrimaryButton=Button(Working?TEXT("Finish now"):LabLabel(TEXT("start"),TEXT("Start researching")),
            [this,Primary](){PrepareLabAction(Primary);},[this,Primary](){return LabActionAvailable(Primary);});
        const TSharedRef<SWidget> SecondaryButton=Button(Working?TEXT("Cancel research"):TEXT("Research instantly"),
            [this,Secondary](){PrepareLabAction(Secondary);},[this,Secondary](){return LabActionAvailable(Secondary);});
        const TSharedRef<SWidget> BuildingButton=Button(Bool(Lab(),TEXT("present"))?TEXT("Building details"):TEXT("Build Monster Lab"),[this](){ShowLabBuilding();});
        Actions->AddSlot().FillWidth(1).Padding(0,0,4,0)[PrimaryButton];Actions->AddSlot().FillWidth(1).Padding(4,0)[SecondaryButton];
        Actions->AddSlot().AutoWidth().Padding(4,0,0,0)[BuildingButton];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("LabBuilding"),BuildingButton);RecordLayoutProbe(TEXT("LabList"),List);RecordLayoutProbe(TEXT("LabDetails"),DetailPanel);
        RecordLayoutProbe(TEXT("LabPortrait"),Portrait);RecordLayoutProbe(TEXT("LabSelectedName"),Name);RecordLayoutProbe(TEXT("LabClock"),Clock);
        RecordLayoutProbe(TEXT("LabStatus"),ReasonScroll);RecordLayoutProbe(TEXT("LabPrimary"),PrimaryButton);RecordLayoutProbe(TEXT("LabSecondary"),SecondaryButton);RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,760,690);
    }
    TSharedRef<SWidget> LabConfirmationDialog()
    {
        using namespace BYMUI;const FString Operation=String(LabQuote,TEXT("operation")),Type=String(LabQuote,TEXT("type"));
        const bool Cancel=Operation==TEXT("labCancel"),Start=Operation==TEXT("labStart"),Instant=Operation==TEXT("labInstant");
        const auto Body=DialogBody(Cancel?TEXT("Cancel research?"):Start?TEXT("Start research?"):TEXT("Complete research now?"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        const TSharedRef<SWidget> Portrait=Image(String(LabPower(Type),TEXT("portrait")),150,150);
        const TSharedRef<SWidget> Offer=Text(LabPowerName(Type)+TEXT(" — Level ")+Count(Number(LabQuote,TEXT("targetLevel"))),17,Ink,true,540);
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,12)[Portrait];Details->AddSlot().AutoHeight().Padding(0,0,0,12)[Offer];
        FString Terms;
        if(Cancel)
        {
            Terms=TEXT("Cancel this research and return at least ")+Count(Number(LabQuote,TEXT("minRefund")))+TEXT(" of the ")
                +Count(Number(LabQuote,TEXT("puttyPaid")))+TEXT(" Putty paid.");
            if(Number(LabQuote,TEXT("lostPutty"))>0)Terms+=TEXT(" Up to ")+Count(Number(LabQuote,TEXT("lostPutty")))
                +TEXT(" Putty cannot fit in storage and will be lost.");
            Terms+=TEXT(" Research progress is lost; completed power levels remain.");
        }
        else if(Start)Terms=TEXT("Spend ")+Count(Number(LabQuote,TEXT("maxPutty")))+TEXT(" Putty to research this level for ")+Duration(Number(LabQuote,TEXT("seconds")))+TEXT(". Its timer continues while you are offline.");
        else if(Instant)Terms=TEXT("Spend up to ")+Count(Number(LabQuote,TEXT("maxPrice")))+TEXT(" Shiny to research this level immediately. No Putty is charged.");
        else Terms=TEXT("Finish the current research for up to ")+Count(Number(LabQuote,TEXT("maxPrice")))+TEXT(" Shiny. The host uses the current remaining-time price, including the original free finish at five minutes or less.");
        const TSharedRef<SWidget> TermsText=Text(Terms,12,Ink,false,540);
        Details->AddSlot().AutoHeight().Padding(0,0,0,12)[TermsText];RecordLayoutProbe(TEXT("LabTermsText"),TermsText);
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1).Padding(0,0,0,12)[Scroll];
        const TSharedRef<SWidget> Status=LiveText([this]()
        {return !Idle()?FString(TEXT("Waiting for the host...")):LabQuoteCurrent()?FString():FString(TEXT("This research offer changed. Go back and review it again."));},11,Red,false,540);
        const TSharedRef<SScrollBox> StatusScroll=SNew(SScrollBox)+SScrollBox::Slot()[Status];
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[SNew(SBox).HeightOverride(44)[StatusScroll]];
        const TSharedRef<SWidget> Back=Button(TEXT("Go back"),[this](){ShowLab();});
        const TSharedRef<SWidget> Confirm=Button(Cancel?TEXT("Confirm cancellation"):Start?TEXT("Start researching"):TEXT("Confirm purchase"),[this](){ConfirmLabAction();},[this](){return LabQuoteCurrent();});
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Back]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Confirm];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("LabOffer"),Offer);RecordLayoutProbe(TEXT("LabPortrait"),Portrait);
        RecordLayoutProbe(TEXT("LabConfirm"),Confirm);RecordLayoutProbe(TEXT("LabBack"),Back);RecordLayoutProbe(TEXT("LabTerms"),Scroll);RecordLayoutProbe(TEXT("LabStatus"),StatusScroll);RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,610,550);
    }

    TSharedRef<SWidget> MonsterNavigation(int32 ActiveTab)
    {
        TSharedRef<SHorizontalBox> Tabs=SNew(SHorizontalBox);
        const TCHAR* Titles[]={ViewingOwnInferno()?TEXT("Incubator"):TEXT("Hatchery"),ViewingOwnInferno()?TEXT("Strongbox"):TEXT("Monster Locker"),ViewingOwnInferno()?TEXT("Infernal Academy"):TEXT("Monster Academy"),TEXT("Monster Juicer"),TEXT("Monster Lab")};
        for(int32 Index=0;Index<5;++Index)
        {
            if((ViewingOwnInferno()&&Index>=3)||(Index==3&&!HasJuicer()))continue;
            const FString Label=(ActiveTab==Index?TEXT("[ "):TEXT(""))+FString(Titles[Index])+(ActiveTab==Index?TEXT(" ]"):TEXT(""));
            const TSharedRef<STextBlock> TabLabel=SNew(STextBlock).Text(FText::FromString(Label)).Font(BYMUI::ButtonFont()).ColorAndOpacity(BYMUI::White).Justification(ETextJustify::Center);
            // Five original-style tabs share the same row height. Scale long
            // labels inside their allotted cell instead of clipping a title or
            // taking height away from existing Hatchery/Academy panels.
            const TSharedRef<SWidget> Tab=SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(7,7)).IsFocusable(false)
                .IsEnabled_Lambda([this](){return Idle();})
                .OnClicked_Lambda([this,Index]()
                {if(Index==4)ShowLab();else if(Index==3)ShowPopup(TEXT("Juicer"));else ShowArmy(Index);
                    if(FSlateApplication::IsInitialized())FSlateApplication::Get().SetAllUserFocusToGameViewport();return FReply::Handled();})
                [SNew(SBox).HeightOverride(18)
                    [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                        [TabLabel]]];
            Tabs->AddSlot().FillWidth(1).Padding(2,0)[Tab];
            RecordLayoutProbe(FName(*(TEXT("MonsterTab_")+FString::FromInt(Index))),Tab);
            RecordLayoutProbe(FName(*(TEXT("MonsterTabLabel_")+FString::FromInt(Index))),TabLabel);
            if(Index==4)RecordLayoutProbe(TEXT("LabShortcut"),Tab);
        }
        return Tabs;
    }
    int64 HCCQueuedHousing()const
    {
        using namespace BYMUI;int64 Required=0;
        for(const auto& Value:Array(HCC(),TEXT("queue")))if(Value.IsValid()&&Value->Type==EJson::Object)
        {
            const auto Entry=Value->AsObject();
            Required+=static_cast<int64>(Number(Entry,TEXT("count")))*static_cast<int64>(Number(MonsterStats(String(Entry,TEXT("type"))),TEXT("housing")));
        }
        for(const auto& Value:Array(Home(),TEXT("hatcheries")))if(Value.IsValid()&&Value->Type==EJson::Object)
        {
            const auto Active=Object(Value->AsObject(),TEXT("active"));
            if(!String(Active,TEXT("id")).IsEmpty())Required+=static_cast<int64>(Number(MonsterStats(String(Active,TEXT("type"))),TEXT("housing")));
        }
        return Required;
    }
    void QueueHCCMonster(const FString& Type)
    {
        if(!ViewingHome())return;
        if(!BYMUI::Bool(HCCTrainOption(Type),TEXT("canTrain")))
        {
            if(PC.IsValid())PC->StatusMessage=BYMUI::String(HCCTrainOption(Type),TEXT("reason"),TEXT("This monster cannot be queued right now."));
            return;
        }
        const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
        Request->SetStringField(TEXT("building"),BYMUI::String(HCC(),TEXT("building")));
        Request->SetStringField(TEXT("type"),Type);Request->SetNumberField(TEXT("count"),1);Command(TEXT("train"),Request);
    }
    TSharedRef<SWidget> HCCMonsterDetails()
    {
        using namespace BYMUI;const FString Type=InspectedMonster;const auto DefinitionObject=MonsterDefinition(Type);
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(0,0,0,5)
            [LiveText([this,Type](){return MonsterName(Type)+TEXT("   ")+MonsterState(Type);},13,Ink,true,440)];
        Details->AddSlot().AutoHeight()
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0)[Image(MonsterArt(DefinitionObject,true),105,126)]
                +SHorizontalBox::Slot().FillWidth(1)[MonsterStatsTable(Type,false)]];
        Details->AddSlot().AutoHeight().Padding(0,5)
            [LiveText([this,Type](){return String(HCCTrainOption(Type),TEXT("reason"));},10,Red,false,440)];
        return SNew(SScrollBox)+SScrollBox::Slot()[Details];
    }
    TSharedRef<SWidget> HCCQueueCard(const TSharedPtr<FJsonObject>& Entry,int32 Slot)
    {
        using namespace BYMUI;const FString EntryId=String(Entry,TEXT("id")),Type=String(Entry,TEXT("type"));
        TSharedRef<SVerticalBox> Card=SNew(SVerticalBox);
        Card->AddSlot().AutoHeight().HAlign(HAlign_Center)[Text(TEXT("QUEUE ")+Count(Slot),9,Muted,true)];
        if(EntryId.IsEmpty())
        {
            Card->AddSlot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[Text(TEXT("Empty"),11,Muted)];
        }
        else
        {
            Card->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,3)[Image(MonsterArt(MonsterDefinition(Type),false),42,34)];
            Card->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(28).Clipping(EWidgetClipping::ClipToBounds)
                .ToolTipText(FText::FromString(MonsterName(Type)))
                [LiveText([this,EntryId,Type](){return MonsterName(Type)+TEXT(" x")+Count(Number(HCCEntry(EntryId),TEXT("count")));},10,Ink,true,108)]];
            Card->AddSlot().AutoHeight().Padding(0,3)[Button(TEXT("Remove 1"),[this,EntryId]()
            {
                const auto Current=HCCEntry(EntryId);if(!Current)return;
                const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
                Request->SetStringField(TEXT("building"),String(HCC(),TEXT("building")));
                Request->SetStringField(TEXT("entry"),EntryId);Request->SetNumberField(TEXT("expectedCount"),Number(Current,TEXT("count")));
                Command(TEXT("cancelTraining"),Request);
            },[this,EntryId](){return ViewingHome()&&!Battle()&&!Bool(Home(),TEXT("underAttack"))
                &&HCCEntry(EntryId).IsValid()&&Bool(HCCEntry(EntryId),TEXT("canCancel"),true);})];
            Card->AddSlot().AutoHeight()[LiveText([this,EntryId](){return TEXT("Refund: ")+Count(Number(HCCEntry(EntryId),TEXT("refundGoo")))+TEXT(" Goo");},9,Muted,false,108)];
        }
        return SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(6)
            [SNew(SBox).WidthOverride(108).HeightOverride(136)[Card]];
    }
    bool HCCFinishStillCurrent()const
    {
        return ViewingHome()&&HasHCC()&&BYMUI::String(HCC(),TEXT("building"))==ConfirmedHCCBuilding
            &&!ConfirmedHCCToken.IsEmpty()&&BYMUI::String(HCC(),TEXT("finishToken"))==ConfirmedHCCToken
            &&BYMUI::Number(HCC(),TEXT("finishCost"))<=ConfirmedHCCCost;
    }
    void ConfirmHCCFinish()
    {
        if(!BYMUI::Bool(HCC(),TEXT("canFinish")))return;
        ConfirmedHCCBuilding=BYMUI::String(HCC(),TEXT("building"));
        ConfirmedHCCToken=BYMUI::String(HCC(),TEXT("finishToken"));
        ConfirmedHCCCost=static_cast<int64>(BYMUI::Number(HCC(),TEXT("finishCost")));
        ShowPopup(TEXT("FinishHCC"));
    }
    TSharedRef<SWidget> HCCDialog()
    {
        using namespace BYMUI;ArmyTab=0;
        const auto Entries=MonsterEntries();
        if(!Entries.IsEmpty()&&!Entries.ContainsByPredicate([this](const TSharedPtr<FJsonObject>& Monster){return String(Monster,TEXT("id"))==InspectedMonster;}))
            InspectedMonster=String(Entries[0],TEXT("id"));
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Hatchery Control Center"));
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[MonsterNavigation(0)];
        Body->AddSlot().AutoHeight().Padding(3,0,3,8)[HatcheryOverdriveBar(840)];
        Body->AddSlot().AutoHeight().Padding(3,0,3,8)[LiveText([this]()
        {
            const double Used=Number(Home(),TEXT("housingUsed")),Capacity=Number(Home(),TEXT("housingCapacity"));
            const int64 Required=HCCQueuedHousing();
            return TEXT("Housing: ")+Count(Used)+TEXT(" / ")+Count(Capacity)+TEXT("   Queued housing: ")+Count(Required)
                +(Used+Required>Capacity?TEXT(" (OVER)"):TEXT(""))+TEXT("   Goo: ")+Count(Number(Object(Home(),TEXT("resources")),TEXT("goo")));
        },11,Ink,true,900)];
        TSharedRef<SVerticalBox> Content=SNew(SVerticalBox);
        TSharedRef<SUniformGridPanel> Icons=SNew(SUniformGridPanel).SlotPadding(FMargin(3));
        for(int32 Index=0;Index<Entries.Num();++Index)
        {
            const auto Monster=Entries[Index];const FString Type=String(Monster,TEXT("id"));
            const TSharedRef<SButton> Choice=SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(2).IsFocusable(false)
                .ToolTipText_Lambda([this,Type]()
                {
                    const auto Option=HCCTrainOption(Type);const FString Reason=String(Option,TEXT("reason"));
                    return FText::FromString(MonsterName(Type)+TEXT("\n")+Count(Number(Option,TEXT("goo"),Number(MonsterStats(Type),TEXT("goo"))))
                        +TEXT(" Goo\n")+(Reason.IsEmpty()?TEXT("Click to add one monster to the queue."):Reason));
                })
                .OnHovered_Lambda([this,Type](){InspectedMonster=Type;if(MonsterDetailsHost)MonsterDetailsHost->SetContent(HCCMonsterDetails());})
                .OnClicked_Lambda([this,Type](){InspectedMonster=Type;QueueHCCMonster(Type);return FReply::Handled();})
                // Keep original hover inspection available for locked/unaffordable
                // monsters. QueueHCCMonster reports the host's reason without
                // sending an invalid order when an inspected icon is clicked.
                .IsEnabled_Lambda([this](){return Idle()&&ViewingHome();})
                [SNew(SBox).WidthOverride(62).HeightOverride(50)
                    [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(MonsterArt(Monster,false)))
                        .ColorAndOpacity_Lambda([this,Type](){return Bool(HCCTrainOption(Type),TEXT("canTrain"))?White:FLinearColor(.5f,.5f,.5f,1.f);})]
                        +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
                            [SNew(STextBlock).Font(ButtonFont(9)).ColorAndOpacity(White).Text_Lambda([this,Type](){return FText::FromString(TEXT("L")+Count(Number(MonsterOption(Type),TEXT("level"),1)));})]]];
            Icons->AddSlot(Index%5,Index/5)
                [SNew(SBorder).BorderImage(WhiteBrush()).Padding(1).BorderBackgroundColor_Lambda([this,Type](){return InspectedMonster==Type?Gold:Paper;})[Choice]];
        }
        const TSharedRef<SScrollBox> Picker=SNew(SScrollBox)+SScrollBox::Slot()[Icons];
        const TSharedRef<SHorizontalBox> MonsterPanel=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,18,0)[SNew(SBox).WidthOverride(370)[Picker]]
            +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(MonsterDetailsHost,SBox)[HCCMonsterDetails()]];
        Content->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(175)[MonsterPanel]];
        Content->AddSlot().AutoHeight().Padding(3,6)[Text(TEXT("Click a monster to queue one. Each group holds up to 20; the first group feeds the next available Hatchery."),10,Muted,false,900)];
        Content->AddSlot().AutoHeight().Padding(3,5)[Text(TEXT("Hatcheries"),13,Ink,true)];
        TSharedRef<SHorizontalBox> ActiveCards=SNew(SHorizontalBox);
        for(const auto& Value:Array(Home(),TEXT("hatcheries")))if(Value.IsValid()&&Value->Type==EJson::Object)
        {
            const auto State=Value->AsObject();const FString Id=String(State,TEXT("building"));
            TSharedRef<SVerticalBox> Slot=SNew(SVerticalBox);
            Slot->AddSlot().AutoHeight().Padding(2,0,2,5)[Text(HatcheryTitle(Id),10,Ink,true,144)];
            const auto Active=Object(State,TEXT("active"));
            if(!String(Active,TEXT("id")).IsEmpty())Slot->AddSlot().AutoHeight()[HatcheryQueueCard(Id,Active,true)];
            else Slot->AddSlot().FillHeight(1)[SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(8)
                [SNew(SBox).WidthOverride(140).MinDesiredHeight(105).VAlign(VAlign_Center)
                    [LiveText([this,Id](){return HatcheryStatus(Id);},10,Muted,false,138)]]];
            ActiveCards->AddSlot().AutoWidth().Padding(0,0,8,0)[Slot];
        }
        Content->AddSlot().AutoHeight()[SNew(SScrollBox).Orientation(Orient_Horizontal)+SScrollBox::Slot()[ActiveCards]];
        Content->AddSlot().AutoHeight().Padding(3,9,3,5)[LiveText([this]()
            {return TEXT("Waiting queue: ")+Count(Array(HCC(),TEXT("queue")).Num())+TEXT(" / ")+Count(Number(HCC(),TEXT("queueCapacity"),7))
                +TEXT(" groups   ")+Count(Number(HCC(),TEXT("queuedCount")))+TEXT(" monsters");},12,Ink,true,900)];
        const auto Waiting=Array(HCC(),TEXT("queue"));TSharedRef<SHorizontalBox> QueueCards=SNew(SHorizontalBox);
        for(int32 Index=0;Index<7;++Index)
        {
            const TSharedPtr<FJsonObject> Entry=Waiting.IsValidIndex(Index)&&Waiting[Index].IsValid()&&Waiting[Index]->Type==EJson::Object?Waiting[Index]->AsObject():nullptr;
            QueueCards->AddSlot().AutoWidth().Padding(0,0,6,0)[HCCQueueCard(Entry,Index+1)];
        }
        Content->AddSlot().AutoHeight()[SNew(SScrollBox).Orientation(Orient_Horizontal)+SScrollBox::Slot()[QueueCards]];
        Content->AddSlot().AutoHeight().Padding(3,7)[Text(TEXT("Housing can be overbooked. Finished monsters wait in their Hatcheries until room is available. Removing a queued or hatching monster refunds its current Goo cost, up to your storage limit."),10,Muted,false,900)];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Content];
        Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("ManagementContent"),Scroll);
        const TSharedRef<SScrollBox> Status=SNew(SScrollBox)+SScrollBox::Slot()[LiveText([this]()
        {
            if(!Bool(HCC(),TEXT("canManage")))return String(HCC(),TEXT("reason"));
            return PC.IsValid()&&PC->IsCommandPending()?FString(TEXT("Working...")):StatusText();
        },10,Red,false,900)];
        Body->AddSlot().AutoHeight().Padding(3,7)[SNew(SBox).MaxDesiredHeight(40)[Status]];RecordLayoutProbe(TEXT("Status"),Status);
        TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox);
        Actions->AddSlot().FillWidth(1).Padding(0,0,6,0)[Button(TEXT("Building details"),[this]()
            {SelectedBuilding=String(HCC(),TEXT("building"));if(PC.IsValid())PC->SelectedBuilding=SelectedBuilding;ShowPopup(TEXT("Building"));})];
        Actions->AddSlot().FillWidth(1).Padding(6,0,0,0)
            [SNew(SBox).ToolTipText_Lambda([this](){return FText::FromString(String(HCC(),TEXT("finishReason")));})
                [Button(TEXT("Finish now"),[this](){ConfirmHCCFinish();},[this](){return Bool(HCC(),TEXT("canFinish"));})]];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,960,740);
    }
    TSharedRef<SWidget> HCCFinishDialog()
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Finish hatching now?"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(4,10)[LiveText([this]()
        {
            return TEXT("Finish ")+Count(Number(HCC(),TEXT("finishCount")))+TEXT(" monsters for ")
                +Count(ConfirmedHCCCost)+TEXT(" Shiny?");
        },15,Ink,true,532)];
        Details->AddSlot().AutoHeight().Padding(4,6)[Text(TEXT("Only the monsters that fit into the currently available Housing space will finish. Any remaining orders stay in the queue."),12,Muted,false,532)];
        Details->AddSlot().AutoHeight().Padding(4,8)[LiveText([this]()
            {return TEXT("Shiny: ")+Count(Number(Shop(),TEXT("shiny")))+TEXT("   Additional housing: ")+Count(Number(HCC(),TEXT("finishHousing")));},12,Ink,true,532)];
        Details->AddSlot().AutoHeight().Padding(4,8)[LiveText([this]()
        {
            return HCCFinishStillCurrent()?String(HCC(),TEXT("finishReason"))
                :FString(TEXT("This queue or quote has changed. Go back and review Finish now again."));
        },11,Red,false,532)];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("ManagementContent"),Scroll);
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){ShowArmy(0);})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Spend Shiny and finish"),[this]()
            {
                if(!HCCFinishStillCurrent())return;
                const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),ConfirmedHCCBuilding);
                Request->SetStringField(TEXT("token"),ConfirmedHCCToken);Request->SetNumberField(TEXT("maxCost"),static_cast<double>(ConfirmedHCCCost));
                Command(TEXT("hccFinish"),Request);
            },[this](){return HCCFinishStillCurrent()&&Bool(HCC(),TEXT("canFinish"));})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,600,370);
    }
    bool JuiceConfirmationStillCurrent()const
    {
        using namespace BYMUI;const auto Option=JuiceBunker.IsEmpty()?JuicerOption(JuiceType):BunkerOption(JuiceBunker,JuiceType);
        return ViewingHome()&&String(Juicer(),TEXT("building"))==JuiceBuilding&&Number(Juicer(),TEXT("level"))==JuiceExpectedLevel
            &&Option.IsValid()&&Number(Option,JuiceBunker.IsEmpty()?TEXT("ready"):TEXT("stored"))==JuiceExpectedReady&&JuiceCount>0&&JuiceCount<=JuiceExpectedReady
            &&Number(Option,TEXT("gooPerMonster"))==JuiceGooPerMonster&&JuiceCount<=Number(Option,TEXT("maxJuiceCount"));
    }
    void ConfirmJuice(const FString& Type,bool All)
    {
        using namespace BYMUI;const auto Option=JuicerOption(Type);
        if(!ViewingHome()||!Bool(Juicer(),TEXT("canManage"))||!Bool(Option,TEXT("canJuice"))||Number(Option,TEXT("maxJuiceCount"))<1)return;
        JuiceBunker.Empty();
        JuiceType=Type;JuiceBuilding=String(Juicer(),TEXT("building"));JuiceExpectedReady=static_cast<int32>(Number(Option,TEXT("ready")));
        JuiceExpectedLevel=static_cast<int32>(Number(Juicer(),TEXT("level")));JuiceCount=All?static_cast<int32>(Number(Option,TEXT("maxJuiceCount"))):1;
        JuiceGooPerMonster=static_cast<int64>(Number(Option,TEXT("gooPerMonster")));ShowPopup(TEXT("ConfirmJuice"));
    }
    void ConfirmBunkerJuice(const FString& Type)
    {
        using namespace BYMUI;const auto Option=BunkerOption(SelectedBunker,Type);
        if(!ViewingHome()||!Bool(Option,TEXT("canJuice"))||Number(Option,TEXT("maxJuiceCount"))<1)return;
        JuiceBunker=SelectedBunker;JuiceType=Type;JuiceBuilding=String(Juicer(),TEXT("building"));
        JuiceExpectedReady=static_cast<int32>(Number(Option,TEXT("stored")));JuiceExpectedLevel=static_cast<int32>(Number(Juicer(),TEXT("level")));
        JuiceCount=1;JuiceGooPerMonster=static_cast<int64>(Number(Option,TEXT("gooPerMonster")));ShowPopup(TEXT("ConfirmJuice"));
    }
    TSharedRef<SWidget> JuicerRow(const FString& Type)
    {
        using namespace BYMUI;const auto Monster=MonsterDefinition(Type);
        TSharedRef<SVerticalBox> Information=SNew(SVerticalBox);
        Information->AddSlot().AutoHeight()[Text(MonsterName(Type),13,Ink,true,350)];
        Information->AddSlot().AutoHeight().Padding(0,4)[LiveText([this,Type]()
        {const auto Option=JuicerOption(Type);return TEXT("Ready: ")+Count(Number(Option,TEXT("ready")))+TEXT("   Housing each: ")+Count(Number(Option,TEXT("housing")));},11,Muted,false,350)];
        Information->AddSlot().AutoHeight()[LiveText([this,Type]()
            {return TEXT("Returns ")+Count(Number(JuicerOption(Type),TEXT("gooPerMonster")))+TEXT(" Goo per monster");},11,Green,true,350)];
        const TSharedRef<SHorizontalBox> Row=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,12,0)[Image(MonsterArt(Monster,false),64,60)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Information]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0,4,0)
                [Button(TEXT("Juice 1"),[this,Type](){ConfirmJuice(Type,false);},[this,Type](){return ViewingHome()&&Bool(JuicerOption(Type),TEXT("canJuice"));})]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,0,0)
                [SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(10,7)).IsFocusable(false)
                    .ToolTipText_Lambda([this,Type](){return FText::FromString(String(JuicerOption(Type),TEXT("juiceReason")));})
                    .IsEnabled_Lambda([this,Type](){return Idle()&&ViewingHome()&&Bool(JuicerOption(Type),TEXT("canJuice"));})
                    .OnClicked_Lambda([this,Type](){ConfirmJuice(Type,true);return FReply::Handled();})
                    [SNew(STextBlock).Font(ButtonFont()).ColorAndOpacity(White).Justification(ETextJustify::Center).Text_Lambda([this,Type]()
                    {
                        const auto Option=JuicerOption(Type);const double Maximum=Number(Option,TEXT("maxJuiceCount"));
                        return FText::FromString(Maximum>0&&Maximum<Number(Option,TEXT("ready"))?TEXT("Juice ")+Count(Maximum):FString(TEXT("Juice all")));
                    })]];
        return SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(9)[Row];
    }
    TSharedRef<SWidget> JuicerDialog()
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Monster Juicer"));
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[MonsterNavigation(3)];
        Body->AddSlot().AutoHeight().Padding(3,0,3,8)[LiveText([this]()
        {return TEXT("Level ")+Count(Number(Juicer(),TEXT("level")))+TEXT("   Goo return: ")+Count(Number(Juicer(),TEXT("percent")))
            +TEXT("%   Housing: ")+Count(Number(Home(),TEXT("housingUsed")))+TEXT(" / ")+Count(Number(Home(),TEXT("housingCapacity")));},12,Ink,true,760)];
        TSharedRef<SScrollBox> List=SNew(SScrollBox);int32 ReadySpecies=0;
        TArray<TSharedPtr<FJsonObject>> Options;
        for(const auto& Value:Array(Juicer(),TEXT("options")))if(Value.IsValid()&&Value->Type==EJson::Object)Options.Add(Value->AsObject());
        Options.Sort([](const TSharedPtr<FJsonObject>& A,const TSharedPtr<FJsonObject>& B)
            {return FCString::Atoi(*String(A,TEXT("type")).Mid(1))<FCString::Atoi(*String(B,TEXT("type")).Mid(1));});
        for(const auto& Option:Options)if(Number(Option,TEXT("ready"))>0)
        {List->AddSlot().Padding(0,0,4,7)[JuicerRow(String(Option,TEXT("type")))];++ReadySpecies;}
        if(ReadySpecies==0)List->AddSlot().Padding(14,30)[Text(TEXT("No monsters are available in Housing. Train monsters in your Hatcheries first. Monsters already on their way to the Juicer are shown below."),13,Muted,false,710)];
        Body->AddSlot().FillHeight(1)[List];RecordLayoutProbe(TEXT("ManagementContent"),List);
        TSharedRef<SVerticalBox> Messages=SNew(SVerticalBox);
        Messages->AddSlot().AutoHeight().Padding(3,7)[LiveText([this]()
        {
            const double CountPending=Number(Juicer(),TEXT("pendingCount"));
            return CountPending>0?Count(CountPending)+TEXT(" monsters are on their way to the Juicer. Estimated return: ")
                +Count(Number(Juicer(),TEXT("pendingGoo")))+TEXT(" Goo.")
                :FString(TEXT("Choose monsters from Housing to turn them back into Goo."));
        },11,Muted,false,760)];
        Messages->AddSlot().AutoHeight().Padding(3,3)[Text(TEXT("Juicing permanently removes the selected monsters. Goo is credited when they reach the Juicer, limited by available storage."),10,Muted,false,760)];
        Messages->AddSlot().AutoHeight().Padding(3,7)[LiveText([this]()
        {return Bool(Juicer(),TEXT("canManage"))?(PC.IsValid()&&PC->IsCommandPending()?FString(TEXT("Working...")):StatusText()):String(Juicer(),TEXT("reason"));},11,Red,false,760)];
        const TSharedRef<SScrollBox> Status=SNew(SScrollBox)+SScrollBox::Slot()[Messages];
        Body->AddSlot().AutoHeight().Padding(0,5)[SNew(SBox).MaxDesiredHeight(116)[Status]];RecordLayoutProbe(TEXT("Status"),Status);
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Building details"),[this]()
                {SelectedBuilding=String(Juicer(),TEXT("building"));if(PC.IsValid())PC->SelectedBuilding=SelectedBuilding;ShowPopup(TEXT("Building"));})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Open Hatchery"),[this](){ShowArmy(0);})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,840,620);
    }
    TSharedRef<SWidget> JuiceConfirmationDialog()
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Body=DialogBody(JuiceCount>1?(JuiceCount==JuiceExpectedReady?TEXT("Juice all?"):TEXT("Juice these monsters?")):TEXT("Juice this monster?"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(4,10)[Text(TEXT("Send ")+Count(JuiceCount)+TEXT(" ")+MonsterName(JuiceType)+TEXT(" to the Monster Juicer?"),15,Ink,true,552)];
        Details->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,5)[Image(MonsterArt(MonsterDefinition(JuiceType),true),95,92)];
        Details->AddSlot().AutoHeight().Padding(4,8)[Text(JuiceBunker.IsEmpty()?TEXT("These monsters will leave your army permanently. This cannot be undone.")
            :TEXT("This defender will leave your Bunker permanently. It will not return to Housing. This cannot be undone."),12,Red,true,552)];
        Details->AddSlot().AutoHeight().Padding(4,6)[LiveText([this]()
        {
            const int64 Nominal=JuiceGooPerMonster*JuiceCount;
            const double Available=FMath::Max(0.,Number(Home(),TEXT("storageCapacity"))-Number(Object(Home(),TEXT("resources")),TEXT("goo")));
            return TEXT("Return: ")+Count(Nominal)+TEXT(" Goo. Current storage has room for ")+Count(FMath::Min(static_cast<double>(Nominal),Available))+TEXT(" Goo.");
        },12,Green,true,552)];
        Details->AddSlot().AutoHeight().Padding(4,4)[Text(TEXT("Goo arrives when the monsters reach the Juicer. The actual credited amount depends on free storage at that time."),11,Muted,false,552)];
        Details->AddSlot().AutoHeight().Padding(4,8)[LiveText([this]()
        {return JuiceConfirmationStillCurrent()?String(Juicer(),TEXT("reason")):FString(TEXT("The available monsters or Juicer have changed. Go back and select them again."));},11,Red,false,552)];
        const TSharedRef<SScrollBox> Scroll=SNew(SScrollBox)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1)[Scroll];RecordLayoutProbe(TEXT("ManagementContent"),Scroll);
        const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Cancel"),[this](){if(JuiceBunker.IsEmpty())ShowPopup(TEXT("Juicer"));else ShowBunker(JuiceBunker);})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Juice monsters"),[this]()
            {
                if(!JuiceConfirmationStillCurrent())return;
                const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>(),Selection=MakeShared<FJsonObject>(),Expected=MakeShared<FJsonObject>();
                Request->SetStringField(TEXT("building"),JuiceBuilding);Selection->SetNumberField(JuiceType,JuiceCount);Expected->SetNumberField(JuiceType,JuiceExpectedReady);
                Request->SetObjectField(TEXT("selection"),Selection);Request->SetObjectField(TEXT("expected"),Expected);
                Request->SetNumberField(TEXT("expectedLevel"),JuiceExpectedLevel);
                if(!JuiceBunker.IsEmpty())Request->SetStringField(TEXT("bunker"),JuiceBunker);
                Command(JuiceBunker.IsEmpty()?TEXT("juice"):TEXT("bunkerJuice"),Request);
            },[this](){return JuiceConfirmationStillCurrent()&&Bool(JuiceBunker.IsEmpty()?JuicerOption(JuiceType):BunkerOption(JuiceBunker,JuiceType),TEXT("canJuice"));})];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,620,520);
    }

    TSharedRef<SWidget> ArmyDialog()
    {
        using namespace BYMUI;
        const float BodyWrap=ArmyTab==0?840.f:780.f;
        ResolveHatcherySelection();
        const auto Entries=MonsterEntries();
        if(!Entries.IsEmpty()&&!Entries.ContainsByPredicate([this](const TSharedPtr<FJsonObject>& M){return BYMUI::String(M,TEXT("id"))==InspectedMonster;}))
            InspectedMonster=String(Entries[0],TEXT("id"));
        const TCHAR* Titles[]={ViewingOwnInferno()?TEXT("Incubator"):TEXT("Hatchery"),ViewingOwnInferno()?TEXT("Strongbox"):TEXT("Monster Locker"),ViewingOwnInferno()?TEXT("Infernal Academy"):TEXT("Monster Academy")};
        TSharedRef<SVerticalBox> Body=DialogBody(Titles[ArmyTab]);
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[MonsterNavigation(ArmyTab)];
        if(ArmyTab==0)Body->AddSlot().AutoHeight().Padding(3,0,3,8)[HatcheryOverdriveBar(840)];
        if(ArmyTab==1||ArmyTab==2)
        {
            const TSharedRef<SWidget> Speedup=Button(ArmyTab==1?TEXT("Speed up this unlock"):TEXT("Speed up this research"),
                [this](){OpenBuildingSpeedup(MonsterWorkSpeedupBuilding());},[this](){return !MonsterWorkSpeedupBuilding().IsEmpty();});
            Body->AddSlot().AutoHeight().Padding(3,0,3,8)
                [SNew(SBox).Visibility_Lambda([this](){return MonsterWorkSpeedupBuilding().IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})[Speedup]];
            RecordLayoutProbe(TEXT("MonsterWorkSpeedup"),Speedup);
        }
        Body->AddSlot().AutoHeight().Padding(3,0,3,8)[LiveText([this]()
        {
            return TEXT("Housing: ")+Count(Number(Home(),TEXT("housingUsed")))+TEXT(" / ")+Count(Number(Home(),TEXT("housingCapacity")))
                +TEXT("   Queued housing: ")+Count(Number(Home(),TEXT("housingQueued")))+TEXT(" (not reserved)");
        },11,Ink,true,BodyWrap)];
        if(Entries.IsEmpty())
        {
            Body->AddSlot().FillHeight(1)[Text(TEXT("Monster information is loading. Your yard must be connected before training or research can begin."),12,Ink,false,780)];
            return Frame(Body,840,720);
        }
        if(ArmyTab==0)
        {
            Body->AddSlot().AutoHeight()[HatcherySelector()];
            // The source Hatchery arranges monster icons in nine columns, above
            // the selected portrait and production statistics.
            TSharedRef<SUniformGridPanel> Icons=SNew(SUniformGridPanel).SlotPadding(FMargin(3));
            for(int32 I=0;I<Entries.Num();++I)
            {
                const auto M=Entries[I];const FString Id=String(M,TEXT("id"));
                Icons->AddSlot(I%9,I/9)
                    [SNew(SBorder).BorderImage(WhiteBrush()).Padding(2)
                        .BorderBackgroundColor_Lambda([this,Id](){return InspectedMonster==Id?Gold:Paper;})
                        [SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(1).IsFocusable(false)
                            .ToolTipText_Lambda([this,Id](){return FText::FromString(MonsterName(Id)+TEXT("\n")+MonsterState(Id));})
                            .OnClicked_Lambda([this,Id](){SelectMonster(Id);return FReply::Handled();})
                            [SNew(SBox).WidthOverride(65).HeightOverride(50)
                                [SNew(SImage).Image(ImageBrush(MonsterArt(M,false)))
                                    .ColorAndOpacity_Lambda([this,Id](){return Bool(MonsterOption(Id),TEXT("unlocked"))?White:FLinearColor(.48f,.48f,.48f,1.f);})]]]];
            }
            Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,8)[Icons];
            Body->AddSlot().FillHeight(1)[SAssignNew(MonsterDetailsHost,SBox)[MonsterDetails()]];
            Body->AddSlot().AutoHeight().Padding(0,8,0,0)[HatcheryQueue()];
        }
        else if(ArmyTab==1)
        {
            // Locker pages and their source ordering are retained instead of
            // flattening every unlock into the Hatchery's production list.
            int32 Pages=1;for(const auto& M:Entries)Pages=FMath::Max(Pages,static_cast<int32>(Number(M,TEXT("sourcePage"),1)));
            LockerPage=FMath::Clamp(LockerPage,1,Pages);
            TSharedRef<SVerticalBox> List=SNew(SVerticalBox);
            bool FoundOnPage=false;
            for(const auto& M:Entries)if(Number(M,TEXT("sourcePage"),1)==LockerPage&&String(M,TEXT("id"))==InspectedMonster)FoundOnPage=true;
            if(!FoundOnPage)for(const auto& M:Entries)if(Number(M,TEXT("sourcePage"),1)==LockerPage){InspectedMonster=String(M,TEXT("id"));break;}
            for(const auto& M:Entries)
            {
                if(Number(M,TEXT("sourcePage"),1)!=LockerPage)continue;
                const FString Id=String(M,TEXT("id"));
                List->AddSlot().AutoHeight().Padding(0,0,0,7)
                    [SNew(SBorder).BorderImage(WhiteBrush()).Padding(2)
                        .BorderBackgroundColor_Lambda([this,Id](){return InspectedMonster==Id?Gold:Paper;})
                        [SNew(SButton).ButtonStyle(&CardStyle).ContentPadding(6).IsFocusable(false)
                            .OnClicked_Lambda([this,Id](){SelectMonster(Id);return FReply::Handled();})
                            [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Text(String(M,TEXT("name")),12,Ink,true,190)]
                                +SVerticalBox::Slot().AutoHeight().Padding(0,4)[LiveText([this,Id](){return MonsterState(Id);},10,Muted,false,190)]]]];
            }
            List->AddSlot().FillHeight(1)[SNew(SBox)];
            List->AddSlot().AutoHeight()[LiveText([this](){return TEXT("Locker page ")+Count(LockerPage);},10,Muted)];
            List->AddSlot().AutoHeight().Padding(0,5)
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1).Padding(0,0,3,0)
                    [Button(TEXT("Previous"),[this](){--LockerPage;bRefreshPopup=true;},[this](){return LockerPage>1;})]
                    +SHorizontalBox::Slot().FillWidth(1)[Button(TEXT("Next"),[this](){++LockerPage;bRefreshPopup=true;},[this,Pages](){return LockerPage<Pages;})]];
            Body->AddSlot().FillHeight(1)
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,16,0)[SNew(SBox).WidthOverride(210)[List]]
                    +SHorizontalBox::Slot().FillWidth(1)[SAssignNew(MonsterDetailsHost,SBox)[MonsterDetails()]]];
        }
        else
        {
            auto ChangeMonster=[this](int32 Step)
            {
                const auto Items=MonsterEntries();if(Items.IsEmpty())return;
                int32 Index=Items.IndexOfByPredicate([this](const TSharedPtr<FJsonObject>& M){return BYMUI::String(M,TEXT("id"))==InspectedMonster;});
                Index=FMath::Clamp(Index+Step,0,Items.Num()-1);SelectMonster(BYMUI::String(Items[Index],TEXT("id")));
            };
            Body->AddSlot().AutoHeight().Padding(0,0,0,10)
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Previous monster"),[ChangeMonster](){ChangeMonster(-1);},[this,Entries](){return InspectedMonster!=String(Entries[0],TEXT("id"));})]
                    +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(TEXT("Compare levels before you research"),11,Muted,false,310)]
                    +SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Next monster"),[ChangeMonster](){ChangeMonster(1);},[this,Entries](){return InspectedMonster!=String(Entries.Last(),TEXT("id"));})]];
            Body->AddSlot().FillHeight(1)[SAssignNew(MonsterDetailsHost,SBox)[MonsterDetails()]];
        }
        Body->AddSlot().AutoHeight().Padding(0,8,0,0)
            [SNew(SBox).MaxDesiredHeight(48)[SNew(SScrollBox)+SScrollBox::Slot()
                [LiveText([this](){return PC.IsValid()&&PC->IsCommandPending()?FString(TEXT("Working...")):StatusText();},10,Red,false,BodyWrap)]]];
        if(ArmyTab!=0)Body->AddSlot().AutoHeight().Padding(0,6,0,0)
            [SNew(SBox).MaxDesiredHeight(48)[SNew(SScrollBox)+SScrollBox::Slot()[LiveText([this](){return MonsterWorkSummary();},10,Muted,false,BodyWrap)]]];
        return Frame(Body,ArmyTab==0?900:840,ArmyTab==0?820:720);
    }
    TSharedPtr<FJsonObject> Catapult()const{return BYMUI::Object(Battle(),TEXT("catapult"));}
    TSharedPtr<FJsonObject> CatapultOffer(const FString& Id)const
    {
        for(const auto& Value:BYMUI::Array(Catapult(),TEXT("offers")))
            if(Value&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("id"))==Id)return Value->AsObject();
        return nullptr;
    }
    FString CatapultLabel(const TCHAR* Key,const TCHAR* Fallback)const
    {return BYMUI::String(BYMUI::Object(Catapult(),TEXT("ui")),Key,Fallback);}
    FString CatapultOfferText(const FString& Id)const
    {
        using namespace BYMUI;const auto Offer=CatapultOffer(Id);if(!Offer)return TEXT("This ammunition is unavailable.");
        const int32 Resource=static_cast<int32>(Number(Offer,TEXT("resource")));
        const FString ResourceName=Resource==1?TEXT("Twigs"):Resource==2?TEXT("Pebbles"):TEXT("Putty");
        const FString Family=Resource==1?CatapultLabel(TEXT("twigs"),TEXT("Twig Missile")):Resource==2?CatapultLabel(TEXT("pebbles"),TEXT("Pebble Bomb")):CatapultLabel(TEXT("putty"),TEXT("Putty Rage"));
        FString Result=String(Offer,TEXT("name"))+TEXT(" ")+Family;
        if(Resource==3)
        {
            FString Description=String(Offer,TEXT("description"));
            Description.ReplaceInline(TEXT("#v1#"),*(Count(Number(Offer,TEXT("speed"))*100)+TEXT("%")));
            Description.ReplaceInline(TEXT("#v2#"),*(Count(Number(Offer,TEXT("armor"))*100)+TEXT("% damage reduction")));
            Description.ReplaceInline(TEXT("#v3#"),*Count(Number(Offer,TEXT("duration"))));
            Result+=TEXT("\n")+PlainText(Description);
        }
        else Result+=TEXT("\nDamage: ")+Count(Number(Offer,TEXT("damage")));
        Result+=TEXT("\nCost: ")+Count(Number(Offer,TEXT("cost")))+TEXT(" ")+ResourceName
            +TEXT("\nRadius: ")+Count(Number(Offer,TEXT("radius")))+TEXT("\nCatapult level ")+Count(Number(Offer,TEXT("requiredLevel")));
        const FString Reason=String(Offer,TEXT("reason"));
        if(Bool(Offer,TEXT("used")))Result+=TEXT("\nAlready used this resource in this invasion.");
        else if(!Reason.IsEmpty())Result+=TEXT("\n")+Reason;
        return Result;
    }
    bool CanArmCatapult(const FString& Id)const
    {return Idle()&&IsAttacking()&&BYMUI::Bool(CatapultOffer(Id),TEXT("available"));}
    void ChooseCatapultAmmo(const FString& Id)
    {
        if(!CanArmCatapult(Id)||!PC.IsValid())return;
        if(PC->ArmCatapult(Id))ClosePopup();
    }
    void CatapultEntryAction()
    {
        if(!PC.IsValid()||!IsAttacking())return;
        if(PC->HasCatapultSelection()){PC->CancelPlacement();ClosePopup();}
        else ShowPopup(TEXT("Catapult"));
    }
    TSharedRef<SWidget> CatapultEntry()
    {
        using namespace BYMUI;
        const auto Entry=SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false)
            .IsEnabled_Lambda([this](){return IsAttacking()&&PC.IsValid()&&(Idle()||PC->HasCatapultSelection());})
            .OnClicked_Lambda([this](){CatapultEntryAction();return FReply::Handled();})
            [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Image(TEXT("buildingthumbs/51.1.png"),40,35)]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                [LiveText([this](){return PC.IsValid()&&PC->HasCatapultSelection()?CatapultLabel(TEXT("cancel"),TEXT("Cancel")):CatapultLabel(TEXT("title"),TEXT("Catapult"));},12,White,true,130)]];
        RecordLayoutProbe(TEXT("CatapultEntry"),Entry);return Entry;
    }
    FSlateFontInfo CatapultSourceFont(int32 Size)const
    {
        const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        return Plugin?FSlateFontInfo(FPaths::Combine(Plugin->GetContentDir(),TEXT("UI/Fonts/VerdanaBold.ttf")),Size):BYMUI::Font(Size);
    }
    TSharedRef<SWidget> CatapultDialog()
    {
        using namespace BYMUI;
        const auto Body=DialogBody(CatapultLabel(TEXT("title"),TEXT("Catapult")));
        const auto Original=SNew(SCanvas);const auto Presentation=Object(Catapult(),TEXT("presentation"));
        auto ArtPath=[&Presentation](const TCHAR* Key){return String(Object(Presentation,Key),TEXT("texture"));};
        // CATAPULTPOPUP_view coordinates are retained, translated by the
        // original background's top-left (104.83,7.91). Ammunition progresses
        // right to left; there is deliberately no fourth Twig item.
        Original->AddSlot().Position(FVector2D(0,0)).Size(FVector2D(329,307))
            [SNew(SImage).Image(ImageBrush(ArtPath(TEXT("popupBackground")))).Visibility(EVisibility::HitTestInvisible)];
        Original->AddSlot().Position(FVector2D(18.32,8.14)).Size(FVector2D(305,289))
            [SNew(SImage).Image(ImageBrush(ArtPath(TEXT("popupOutline")))).Visibility(EVisibility::HitTestInvisible)];
        const TCHAR* HeadingKeys[]={TEXT("twigsHeading"),TEXT("pebblesHeading"),TEXT("puttyHeading")};
        const TCHAR* Headings[]={TEXT("Twig Missiles"),TEXT("Pebble Bombs"),TEXT("Putty Rage")};
        const double HeadingX[]={213.27,215.77,195.77},HeadingY[]={14.74,115.19,211.19},HeadingWidth[]={104.4,102.4,121.9};
        for(int32 Index=0;Index<3;++Index)
            Original->AddSlot().Position(FVector2D(HeadingX[Index],HeadingY[Index])).Size(FVector2D(HeadingWidth[Index],20))
                [SNew(STextBlock).Text(FText::FromString(CatapultLabel(HeadingKeys[Index],Headings[Index]))).Font(CatapultSourceFont(11))
                    .Justification(ETextJustify::Right).ColorAndOpacity(Ink)];
        for(const auto& Value:Array(Catapult(),TEXT("offers")))
        {
            if(!Value||Value->Type!=EJson::Object)continue;
            const auto Offer=Value->AsObject();const FString Id=String(Offer,TEXT("id"));
            const auto Position=Array(Object(Presentation,TEXT("sourceBombPositions")),*Id);if(Position.Num()!=2)continue;
            const auto Picture=SNew(SImage).Image(ImageBrush(String(Offer,TEXT("image")))).Visibility(EVisibility::HitTestInvisible);
            const auto Name=SNew(STextBlock).Text(FText::FromString(String(Offer,TEXT("name")))).Font(CatapultSourceFont(9)).ColorAndOpacity(Ink);
            const auto Card=SNew(SOverlay)
                +SOverlay::Slot()[SNew(SImage).Image(ImageBrush(ArtPath(TEXT("itemFrame")))).Visibility(EVisibility::HitTestInvisible)]
                +SOverlay::Slot()[Picture]
                +SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(18)
                    [SNew(SOverlay)+SOverlay::Slot()[SNew(SImage).Image(ImageBrush(ArtPath(TEXT("itemLabelBackground")))).Visibility(EVisibility::HitTestInvisible)]
                        +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Name]]];
            const auto Item=SNew(SButton).ButtonStyle(&WorkerStyle).ContentPadding(0).IsFocusable(false)
                .IsEnabled_Lambda([this,Id](){return CanArmCatapult(Id);})
                .ToolTipText_Lambda([this,Id](){return FText::FromString(CatapultOfferText(Id));})
                .OnHovered_Lambda([this,Id](){InspectedCatapultItem=Id;})
                .OnClicked_Lambda([this,Id](){ChooseCatapultAmmo(Id);return FReply::Handled();})[Card];
            // The visible source card uses its original 60x60 size. Its wrapper
            // retains a tooltip for locked, used and unaffordable ammunition.
            const auto Wrapper=SNew(SBox).ToolTipText_Lambda([this,Id](){return FText::FromString(CatapultOfferText(Id));})[Item];
            Original->AddSlot().Position(FVector2D(Position[0]->AsNumber()-104.83,Position[1]->AsNumber()-7.91)).Size(FVector2D(60,60))[Wrapper];
            RecordLayoutProbe(FName(*(TEXT("CatapultTooltip_")+Id)),Wrapper);
            RecordLayoutProbe(FName(*(TEXT("CatapultItem_")+Id)),Item);RecordLayoutProbe(FName(*(TEXT("CatapultArt_")+Id)),Picture);
            RecordLayoutProbe(FName(*(TEXT("CatapultName_")+Id)),Name);
        }
        const auto OriginalBox=SNew(SBox).WidthOverride(335).HeightOverride(315)[Original];
        const auto DetailsText=LiveText([this](){return CatapultOfferText(InspectedCatapultItem);},12,Ink,false,250);
        const auto Details=SNew(SScrollBox)+SScrollBox::Slot()[DetailsText];
        const auto Rows=SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[OriginalBox]
            +SHorizontalBox::Slot().FillWidth(1).Padding(12,6,0,0)[SNew(SBox).HeightOverride(309)[Details]];
        Body->AddSlot().FillHeight(1)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [SNew(SBox).WidthOverride(610).HeightOverride(315)[Rows]]];
        const auto Help=LiveText([this]()
        {
            return TEXT("Catapult level ")+Count(Number(Catapult(),TEXT("level")))
                +TEXT(". Fire each resource once per invasion. Select ammunition, then choose a valid target. Resources are spent only when you fire; Escape cancels.");
        },11,Muted,false,610);
        const auto Status=SNew(SScrollBox)+SScrollBox::Slot()[Help];
        Body->AddSlot().AutoHeight().Padding(0,8,0,0)[SNew(SBox).HeightOverride(60)[Status]];
        RecordLayoutProbe(TEXT("CatapultOriginalPanel"),OriginalBox);RecordLayoutProbe(TEXT("CatapultDetails"),Details);
        RecordLayoutProbe(TEXT("CatapultStatus"),Status);RecordLayoutProbe(TEXT("CatapultDetailsText"),DetailsText);
        return Frame(Body,680,490);
    }
    bool DeploymentMonsterVisible(const FString& Id)const
    {return !UsingInfernoResources()||Id.StartsWith(TEXT("IC"));}
    void RefreshDeployment()
    {
        if(!DeploymentHost)return;
        if(!IsAttacking()){SeenDeployment.Empty();DeploymentHost->SetContent(SNullWidget::NullWidget);DeploymentHost->SetVisibility(EVisibility::Collapsed);return;}
        // Only these identities determine the tray's static controls. Damage
        // to a building must not interrupt an active click or reset scrolling.
        using namespace BYMUI;
        const auto Roster=Array(Object(Snapshot,TEXT("catalog")),TEXT("monsters"));
        const bool bInfernoArmy=UsingInfernoResources();
        FString Key=bInfernoArmy?TEXT("inferno"):TEXT("surface");
        if(!bInfernoArmy)
        {
            const auto Active=Object(Champions(),TEXT("active"));
            Key+=TEXT("|");Key+=String(Active,TEXT("id"));Key+=TEXT("|");Key+=String(Active,TEXT("type"));
            Key+=TEXT("|");Key+=FString::FromInt(static_cast<int32>(Number(Active,TEXT("level"))));
        }
        for(const auto& V:Roster)if(V&&V->Type==EJson::Object)
        {Key+=TEXT("|");Key+=String(V->AsObject(),TEXT("id"));}
        if(Key==SeenDeployment)return;
        SeenDeployment=MoveTemp(Key);
        TSharedRef<SVerticalBox> Tray=SNew(SVerticalBox);
        if(!UsingInfernoResources())
        {
            Tray->AddSlot().AutoHeight().Padding(0,0,0,8)[CatapultEntry()];
            Tray->AddSlot().AutoHeight().Padding(0,0,0,8)[ChampionDeploymentEntry()];
            Tray->AddSlot().AutoHeight().Padding(0,0,0,8)[ChaosDeploymentEntry()];
        }
        Tray->AddSlot().AutoHeight()[Text(UsingInfernoResources()?TEXT("Inferno army"):TEXT("Flinger"),17,White,true)];
        Tray->AddSlot().AutoHeight().Padding(0,4,0,7)[LiveText([this](){return Count(Number(Battle(),TEXT("flingerUsed")))+TEXT(" / ")+Count(Number(Battle(),TEXT("flingerCapacity")))+TEXT(" capacity");},11,Gold)];
        Tray->AddSlot().AutoHeight().Padding(0,0,0,8)[Text(TEXT("Choose a monster, then click a clear point along the yard edge."),10,White,false,190)];
        TSharedRef<SScrollBox> Scroll=SNew(SScrollBox);
        for(const auto& V:Roster)
        {
            if(!V||V->Type!=EJson::Object)continue;
            const auto M=V->AsObject();const FString Id=String(M,TEXT("id")),Name=String(M,TEXT("name"));
            if(!DeploymentMonsterVisible(Id))continue;
            Scroll->AddSlot().Padding(0,0,0,5)
                [SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false)
                    .IsEnabled_Lambda([this,Id](){return Idle()&&IsAttacking()&&Bool(Battle(),TEXT("canDeploy"))&&Number(Object(Home(),TEXT("army")),*Id)>0&&Number(MonsterStats(Id),TEXT("housing"),1)<=Number(Battle(),TEXT("flingerRemaining"));})
                    .OnClicked_Lambda([this,Id,Name](){if(PC.IsValid()){PC->CancelPlacement();PC->SelectedMonsterType=Id;PC->SelectedMonsterCount=1;PC->PlacementMode=TEXT("deploy");PC->StatusMessage=(UsingInfernoResources()?TEXT("Deploy "):TEXT("Fling "))+Name+TEXT(": click the deployment band around the yard.");}return FReply::Handled();})
                    [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)[Image(String(M,TEXT("menuTexture"),String(M,TEXT("texture"))),42,40)]
                        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                            [SNew(STextBlock).Text_Lambda([this,Id,Name,Label=MakeShared<FSnapshotLabel>()]()
                            {
                                if(!Snapshot)return FText::GetEmpty();
                                if(Label->Source.Pin()!=Snapshot)
                                {
                                    Label->Source=Snapshot;
                                    Label->Text=FText::FromString(Name+TEXT(" L")+Count(FMath::Max(1.,Number(MonsterStats(Id),TEXT("level"),1)))+TEXT("  x")+Count(Number(Object(Home(),TEXT("army")),*Id)));
                                }
                                return Label->Text;
                            }).Font(ButtonFont(11)).ColorAndOpacity(White).AutoWrapText(false).WrapTextAt(110)]]];
        }
        Tray->AddSlot().FillHeight(1)[Scroll];
        DeploymentHost->SetContent(Wood(Tray,FMargin(10)));DeploymentHost->SetVisibility(EVisibility::Visible);
    }
    void RequestMap()
    {if(PC.IsValid())PC->RequestWorldMap(MapCenterX,MapCenterY,15,SelectedMapCellId,MapOwnedPage);}
    TSharedPtr<FJsonObject> MapCell()const
    {
        const auto Selected=BYMUI::Object(WorldMap,TEXT("selected"));
        if(Selected&&BYMUI::String(Selected,TEXT("id"))==SelectedMapCellId)return Selected;
        // A terrain hex has no separate detail object. Cache its summary once
        // per response instead of scanning up to 961 cells for every live label.
        if(!WorldMap||SelectedMapCellId.IsEmpty())return nullptr;
        if(SummarySource.Pin()!=WorldMap||SummaryCellId!=SelectedMapCellId)
        {
            // A bare terrain selection can leave the visible receiver window as
            // the camera pans. Retain that non-actionable coordinate until a
            // newer summary for the same location is present.
            if(SummaryCellId!=SelectedMapCellId||BYMUI::Number(CellSummary,TEXT("kind"))!=100
                ||!BYMUI::Bool(WorldMap,TEXT("available")))CellSummary.Reset();
            SummarySource=WorldMap;SummaryCellId=SelectedMapCellId;
            const TArray<TSharedPtr<FJsonValue>>* Cells=nullptr;
            if(WorldMap->TryGetArrayField(TEXT("cells"),Cells)&&Cells)
                for(const auto& Value:*Cells)
                    if(Value&&Value->Type==EJson::Object&&BYMUI::String(Value->AsObject(),TEXT("id"))==SelectedMapCellId)
                    {CellSummary=Value->AsObject();break;}
        }
        return CellSummary;
    }
    bool MapSelectionReady()const
    {
        const auto Detail=BYMUI::Object(WorldMap,TEXT("selected"));
        return BYMUI::Bool(WorldMap,TEXT("available"))&&Detail&&!SelectedMapCellId.IsEmpty()
            &&BYMUI::String(Detail,TEXT("id"))==SelectedMapCellId;
    }
    FString MapCellKind(const TSharedPtr<FJsonObject>& Cell)const
    {
        switch(static_cast<int32>(BYMUI::Number(Cell,TEXT("kind"))))
        {
            case 101:return TEXT("Backyard");
            case 102:return TEXT("Resource Outpost");
            case 103:return TEXT("Stronghold");
            case 104:return TEXT("Fortification");
            case 1:return TEXT("Wild Monster Outpost");
            default:return TEXT("Open terrain");
        }
    }
    FString MapCellTitle(const TSharedPtr<FJsonObject>& Cell)const
    {
        if(!Cell)return TEXT("Select a cell");
        const FString Name=BYMUI::String(Cell,TEXT("name"));
        if(!Name.IsEmpty())return Name;
        const FString Owner=BYMUI::String(Cell,TEXT("ownerName"));
        return BYMUI::Number(Cell,TEXT("kind"))==101&&!Owner.IsEmpty()?Owner:MapCellKind(Cell);
    }
    void SelectMapCell(const FString& Id)
    {
        if(Popup!=TEXT("MapRoom")||!BYMUI::Bool(WorldMap,TEXT("available")))return;
        SelectedMapCellId=Id;bPlanetDetails=true;PlanetNotice.Empty();
        if(MapDetails)MapDetails->ScrollToStart();
        RequestMap();
    }
    void FocusMapCell(const TSharedPtr<FJsonObject>& Cell)
    {
        if(!Cell)return;
        SelectedMapCellId=BYMUI::String(Cell,TEXT("id"));
        MapCenterX=static_cast<int32>(BYMUI::Number(Cell,TEXT("x")));
        MapCenterY=static_cast<int32>(BYMUI::Number(Cell,TEXT("y")));
        bMapCentered=true;bPlanetDetails=true;SyncPlanetJumpFields();
        if(MapDetails)MapDetails->ScrollToStart();
        if(MapCanvas)MapCanvas->CenterOn(MapCenterX,MapCenterY);else RequestMap();
    }
    void MapCommand(const FString& Operation)
    {
        if(!MapSelectionReady()||!Idle())return;
        const auto Cell=MapCell();if(!Cell)return;
        const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("cell"),BYMUI::String(Cell,TEXT("id")));
        if(Operation==TEXT("mapBookmark"))Request->SetBoolField(TEXT("enabled"),!BYMUI::Bool(Cell,TEXT("bookmarked")));
        Request->SetNumberField(TEXT("expectedRevision"),BYMUI::Number(Cell,TEXT("attackRevision")));
        Command(Operation,Request);
    }
    void ConfirmMapAction(const FString& Name,const TSharedPtr<FJsonObject>& ViewedCell=nullptr)
    {
        if(Name==TEXT("MapRelocate"))
        {
            MapConfirmedCell=BYMUI::String(WorldMap,TEXT("homeCellId"));MapConfirmedTitle=TEXT("Your backyard");
            ShowPopup(Name);return;
        }
        if(!ViewedCell&&!MapSelectionReady())return;
        const auto Cell=ViewedCell?ViewedCell:MapCell();if(!Cell)return;
        SelectedMapCellId=BYMUI::String(Cell,TEXT("id"));
        MapConfirmedTitle=MapCellTitle(Cell);
        MapConfirmedCell=BYMUI::String(Cell,TEXT("id"));MapConfirmedOwner=BYMUI::String(Cell,TEXT("ownerId"));
        MapConfirmedRevision=static_cast<int64>(BYMUI::Number(Cell,TEXT("attackRevision")));
        MapConfirmedCost=BYMUI::Object(Cell,Name==TEXT("MapRelocate")?TEXT("relocateCost"):TEXT("attackCost"));
        ShowPopup(Name);
    }
    TSharedRef<SWidget> MapConfirmationDialog()
    {
        using namespace BYMUI;const FString Action=Popup;
        const bool Abandon=Action==TEXT("MapAbandon"),Relocate=Action==TEXT("MapRelocate");
        const auto Body=DialogBody(Abandon?TEXT("Abandon territory?"):Relocate?TEXT("Relocate your backyard?"):TEXT("Attack this yard?"));
        const auto Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(4,10)[Text(MapConfirmedTitle,18,Ink,true,490)];
        if(Abandon)
            Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("This territory will no longer belong to you. Its range, production and bonuses will be lost. You will have to conquer it again to reclaim it."),12,Muted,false,490)];
        else if(Relocate)
            Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("Relocate your backyard to a random available location on this host's world map. There is no relocation fee. Your captured Resource Outposts and Strongholds stay where they are; the old surrounding Fortifications are reset. The host chooses a valid destination before moving your backyard."),12,Muted,false,490)];
        else
        {
            Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("Attack cost"),14,Ink,true)];
            Details->AddSlot().AutoHeight().Padding(4,4)[Text(Cost(MapConfirmedCost),12,Ink,false,490)];
            Details->AddSlot().AutoHeight().Padding(4,8)[Text(TEXT("Deploy your trained army and deal at least 90% damage to non-wall buildings. Resource Outposts, Strongholds and Fortifications are captured; Wild Monster Outposts are destroyed. Main backyards stay with their owner."),12,Muted,false,490)];
        }
        Details->AddSlot().AutoHeight().Padding(4,8)[LiveText([this](){return StatusText();},11,Red,false,490)];
        Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
        const auto Actions=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[this](){OpenMapRoom();})]
            +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(Abandon?TEXT("Abandon"):Relocate?TEXT("Relocate"):TEXT("Attack"),[this,Abandon,Relocate]()
            {
                const auto Request=MakeShared<FJsonObject>();
                if(Relocate)
                {
                    Request->SetStringField(TEXT("mode"),TEXT("random"));Request->SetStringField(TEXT("expectedHome"),MapConfirmedCell);
                    Command(TEXT("mapRelocate"),Request);return;
                }
                Request->SetStringField(TEXT("cell"),MapConfirmedCell);
                Request->SetStringField(TEXT("expectedOwner"),MapConfirmedOwner);Request->SetNumberField(TEXT("expectedRevision"),MapConfirmedRevision);
                Request->SetObjectField(TEXT("maxCost"),MapConfirmedCost?MapConfirmedCost.ToSharedRef():MakeShared<FJsonObject>());
                Command(Abandon?TEXT("mapAbandon"):TEXT("mapInvade"),Request);
            })];
        Body->AddSlot().AutoHeight()[Actions];RecordLayoutProbe(TEXT("Actions"),Actions);
        return Frame(Body,550,440);
    }
    bool IsPlanetConfirmation()const
    {
        return Popup==TEXT("MapAttack")||Popup==TEXT("MapAbandon")||Popup==TEXT("MapRelocate")
            ||(Popup==TEXT("ProtectionConfirm")&&PlanetScreen&&PC.IsValid()&&PC->PendingProtectionOperation==TEXT("mapInvade"));
    }
    void DismissPlanetOrPopup()
    {
        if(!PlanetScreen||!IsPlanetConfirmation()){ClosePopup();return;}
        if(!Idle())return;
        if(Popup==TEXT("ProtectionConfirm")&&PC.IsValid())PC->CancelProtectionAction();
        ShowPopup(TEXT("MapRoom"));
    }

    void RefreshPlanetScreen()
    {
        const bool bOpening=!PlanetScreen;
        if(bOpening)PlanetScreen=MapRoomDialog();
        if(bOpening||!PlanetHost->GetVisibility().IsVisible())PlanetHost->SetContent(PlanetScreen.ToSharedRef());
        PlanetHost->SetVisibility(EVisibility::Visible);
        const bool bConfirm=IsPlanetConfirmation();
        const bool bChangeFocus=bOpening||bConfirm||PlanetModal->GetVisibility().IsVisible();
        if(bConfirm)
        {
            // Hold the world, scroll positions and camera steady behind the
            // confirmation. Hit testing and keyboard focus belong to the modal.
            PlanetModal->SetContent(SNew(SBorder).BorderImage(BYMUI::WhiteBrush())
                .BorderBackgroundColor(FLinearColor(.002f,.008f,.018f,.72f)).Padding(12)
                .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
                .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    .HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [Popup==TEXT("ProtectionConfirm")?ProtectionConfirmationDialog():MapConfirmationDialog()]]);
            PlanetModal->SetVisibility(EVisibility::Visible);
        }
        else
        {
            PlanetModal->SetVisibility(EVisibility::Collapsed);
            PlanetModal->SetContent(SNullWidget::NullWidget);
        }
        if(bChangeFocus&&PC.IsValid()&&FSlateApplication::IsInitialized())
        {
            if(bConfirm)FSlateApplication::Get().SetKeyboardFocus(AsShared(),EFocusCause::SetDirectly);
            else FSlateApplication::Get().SetKeyboardFocus(MapCanvas,EFocusCause::SetDirectly);
        }
    }
    void SyncPlanetJumpFields()
    {
        // Group separators in a localized number would fail the digit parser
        // for valid coordinates on expanded, multi-region worlds.
        if(MapJumpX)MapJumpX->SetText(FText::FromString(FString::FromInt(MapCenterX)));
        if(MapJumpY)MapJumpY->SetText(FText::FromString(FString::FromInt(MapCenterY)));
    }
    void FindPlanetHome()
    {
        if(!MapCanvas||!BYMUI::Bool(WorldMap,TEXT("available")))return;
        MapCenterX=static_cast<int32>(BYMUI::Number(WorldMap,TEXT("homeX"),250));
        MapCenterY=static_cast<int32>(BYMUI::Number(WorldMap,TEXT("homeY"),250));
        SelectedMapCellId=BYMUI::String(WorldMap,TEXT("homeCellId"));
        bMapCentered=true;PlanetNotice.Empty();SyncPlanetJumpFields();
        if(MapDetails)MapDetails->ScrollToStart();
        MapCanvas->CenterOn(MapCenterX,MapCenterY);
    }
    FReply PlanetFocusReply()
    {
        if(MapCanvas&&Popup==TEXT("MapRoom"))return FReply::Handled().SetUserFocus(MapCanvas.ToSharedRef(),EFocusCause::SetDirectly);
        return FReply::Handled();
    }
    TSharedRef<SWidget> PlanetButton(const FString& Label,TFunction<void()> Action,TFunction<bool()> Enabled=TFunction<bool()>())
    {
        return SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(FMargin(2,1))
            .HAlign(HAlign_Center).VAlign(VAlign_Center).IsEnabled_Lambda([Enabled](){return !Enabled||Enabled();})
            .OnClicked_Lambda([this,Action](){Action();return PlanetFocusReply();})
            [SNew(STextBlock).Text(FText::FromString(Label)).Font(BYMUI::ButtonFont(11)).ColorAndOpacity(BYMUI::White)];
    }
    // Only the controls scale down at high DPI. The world always receives its
    // actual fill geometry, including ultrawide, resized and panel-hidden views.
    float PlanetControlScale()const
    {return FMath::Clamp(FMath::Min(ViewportWidth/980.f,ViewportHeight/560.f),.05f,1.f);}
    TSharedRef<SWidget> PlanetBand(const TSharedRef<SWidget>& Row)
    {
        return SNew(SBox).HeightOverride_Lambda([this](){return FOptionalSize(56.f*PlanetControlScale());})
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                [SNew(SBox).HeightOverride(56.f).WidthOverride_Lambda([this](){return FOptionalSize(ViewportWidth/PlanetControlScale());})
                    [Wood(Row,FMargin(14,9))]]];
    }
    FString PlanetIcon(const TSharedPtr<FJsonObject>& Cell,bool bThumbnail)const
    {
        switch(static_cast<int32>(BYMUI::Number(Cell,TEXT("kind"))))
        {
            case 101:return TEXT("worldmap/icons/player_base.png");
            case 102:return bThumbnail?TEXT("worldmap/hud/bookmark_thumbnail_resource.png"):TEXT("worldmap/icons/resource_cell.png");
            case 103:return bThumbnail?TEXT("worldmap/hud/bookmark_thumbnail_stronghold.png"):TEXT("worldmap/icons/guard_tower.png");
            case 104:return TEXT("worldmap/icons/fortification_v2.png");
            case 1:return TEXT("worldmap/icons/wild_monster_base_v2.png");
            default:return TEXT("worldmap/tiles/clover01.png");
        }
    }
    void RefreshMapPlaces()
    {
        using namespace BYMUI;
        if(!MapPlaces)return;
        MapPlaces->ClearChildren();MapPlaces->ScrollToStart();
        const auto Entries=Array(WorldMap,MapListTab==0?TEXT("ownedCells"):TEXT("bookmarks"));
        for(const auto& Value:Entries)
        {
            if(!Value||Value->Type!=EJson::Object)continue;
            const auto Cell=Value->AsObject();
            const FString Location=FString::Printf(TEXT("%d, %d"),static_cast<int32>(Number(Cell,TEXT("x"))),static_cast<int32>(Number(Cell,TEXT("y"))));
            MapPlaces->AddSlot().Padding(0,2,6,1)
                [SNew(SButton).ButtonStyle(&CardStyle).IsFocusable(false).ContentPadding(1)
                    .OnClicked_Lambda([this,Cell](){FocusMapCell(Cell);return PlanetFocusReply();})
                    [SNew(SHorizontalBox)
                        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)[Image(PlanetIcon(Cell,true),40,32)]
                        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SVerticalBox)
                            +SVerticalBox::Slot().AutoHeight()[Text(MapCellTitle(Cell),11,Ink,true,180)]
                            +SVerticalBox::Slot().AutoHeight()[Text(Location,10,Muted)]]]];
        }
        if(Entries.IsEmpty())MapPlaces->AddSlot().Padding(4,6)
            [Text(MapListTab==0?TEXT("Captured territories appear here."):TEXT("Use the star on a selected site to save it here."),11,Muted,false,238)];
    }
    FString PlanetCellInfo()const
    {
        using namespace BYMUI;
        const auto Cell=MapCell();
        if(!Cell)return SelectedMapCellId.IsEmpty()?TEXT("Select a hex to inspect its territory."):TEXT("Checking this location…");
        FString Result=FString::Printf(TEXT("%d, %d"),static_cast<int32>(Number(Cell,TEXT("x"))),static_cast<int32>(Number(Cell,TEXT("y"))));
        const int32 Kind=static_cast<int32>(Number(Cell,TEXT("kind")));
        if(Number(Cell,TEXT("level"))>0)Result+=TEXT("    •    Level ")+Count(Number(Cell,TEXT("level")));
        if(Kind==100)return Result+TEXT("\nUnoccupied ground");
        if(MapCellKind(Cell)!=MapCellTitle(Cell))Result+=TEXT("\n")+MapCellKind(Cell);
        if(Bool(Cell,TEXT("owned")))Result+=TEXT("\nYour territory");
        else if(!String(Cell,TEXT("ownerName")).IsEmpty()&&Kind!=101)Result+=TEXT("\n")+String(Cell,TEXT("ownerName"));
        if(!MapSelectionReady())return Result+TEXT("\nChecking site details…");
        if(Number(Cell,TEXT("range"))>0)Result+=TEXT("\nAttack range   ")+Count(Number(Cell,TEXT("range")))+TEXT(" hexes");
        if(Number(Cell,TEXT("productionPerSecond"))>0)Result+=TEXT("\nProduction   +")+Count(Number(Cell,TEXT("productionPerSecond"))*60)+TEXT(" / min each");
        if(Number(Cell,TEXT("resourceCapacity"))>0)Result+=TEXT("\nStorage   +")+Count(Number(Cell,TEXT("resourceCapacity")))+TEXT(" each");
        if(Number(Cell,TEXT("monsterBonus"))>0)Result+=TEXT("\nMonster damage   +")+Count(Number(Cell,TEXT("monsterBonus")))+TEXT("%");
        if(Number(Cell,TEXT("towerBonus"))>0)Result+=TEXT("\nTower damage   +")+Count(Number(Cell,TEXT("towerBonus")))+TEXT("%");
        if(Number(Cell,TEXT("damageReduction"))>0)Result+=TEXT("\nFortification   ")+Count(Number(Cell,TEXT("damageReduction")))+TEXT("% damage reduction");
        if(Number(Cell,TEXT("damagePercent"))>0)Result+=TEXT("\nDamage   ")+Count(Number(Cell,TEXT("damagePercent")))+TEXT("%");
        const double Shield=Number(Cell,TEXT("shieldUntil"))-ServerNow();if(Shield>0)Result+=TEXT("\nProtected for ")+Duration(Shield);
        const double Regrow=Number(Cell,TEXT("destroyedUntil"))-ServerNow();if(Regrow>0)Result+=TEXT("\nReturns in ")+Duration(Regrow);
        if(!Bool(Cell,TEXT("owned")))
        {
            const double Distance=Number(Cell,TEXT("distanceBeyondRange"));
            if(Distance>0)Result+=TEXT("\n")+Count(Distance)+TEXT(" hexes beyond your range");
            if(const auto Quote=Object(Cell,TEXT("attackCost")))
                Result+=Distance>0?TEXT("\nTravel cost   ")+Cost(Quote):FString(TEXT("\nIn range   •   Free travel"));
        }
        return Result;
    }
    TSharedRef<SWidget> PlanetSidebar()
    {
        using namespace BYMUI;
        const auto Sidebar=SNew(SVerticalBox);
        const auto Selected=SNew(SVerticalBox);
        Selected->AddSlot().AutoHeight().Padding(0,1,0,6)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,8,0)
                    [SNew(SBox).WidthOverride(46).HeightOverride(50)
                        [SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                            [SNew(SImage).Image_Lambda([this]()->const FSlateBrush*{return ImageBrush(PlanetIcon(MapCell(),false));})]]]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                    [LiveText([this](){return MapCellTitle(MapCell());},15,Ink,true,182)]];
        Selected->AddSlot().AutoHeight().Padding(1,0,1,5)[LiveText([this](){return PlanetCellInfo();},11,Ink,false,236)];
        Selected->AddSlot().AutoHeight().Padding(1,3)[LiveText([this](){return String(MapCell(),TEXT("captureRule"));},10,Muted,false,236)];
        Selected->AddSlot().AutoHeight().Padding(1,3)[LiveText([this]()
        {
            const auto Cell=MapCell();
            if(!MapSelectionReady()||(Bool(Cell,TEXT("owned"))&&Number(Cell,TEXT("kind"))==101))return FString();
            return String(Cell,Bool(Cell,TEXT("owned"))?TEXT("manageReason"):TEXT("reason"));
        },10,Red,false,236)];
        Sidebar->AddSlot().FillHeight(.62f)
            [SAssignNew(MapDetails,SScrollBox)+SScrollBox::Slot().Padding(0,0,6,0)[Selected]];
        RecordLayoutProbe(TEXT("MapDetails"),MapDetails.ToSharedRef());
        // Keep actions reachable even if a long player name or explanation scrolls.
        const auto CanUse=[this](){return Idle()&&MapSelectionReady();};
        Sidebar->AddSlot().AutoHeight().Padding(0,4)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,2,0)
                    [SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                        .IsEnabled_Lambda([this,CanUse](){return CanUse()&&(Bool(MapCell(),TEXT("canScout"))||Bool(MapCell(),TEXT("canEnter")));})
                        .OnClicked_Lambda([this](){MapCommand(TEXT("mapInspect"));return PlanetFocusReply();})
                        [SNew(STextBlock).Font(ButtonFont(12)).ColorAndOpacity(White)
                            .Text_Lambda([this](){return FText::FromString(Bool(MapCell(),TEXT("owned"))?TEXT("Enter"):TEXT("Scout"));})]]
                +SHorizontalBox::Slot().FillWidth(1).Padding(2,0,4,0)
                    [PlanetButton(TEXT("Attack"),[this](){ConfirmMapAction(TEXT("MapAttack"));},[this,CanUse](){return CanUse()&&Bool(MapCell(),TEXT("canAttack"));})]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                    [SNew(SButton).ButtonStyle(&WorkerStyle).IsFocusable(false).ContentPadding(0)
                        .IsEnabled_Lambda(CanUse)
                        .ToolTipText_Lambda([this](){return FText::FromString(Bool(MapCell(),TEXT("bookmarked"))?TEXT("Remove bookmark"):TEXT("Bookmark this site"));})
                        .OnClicked_Lambda([this](){MapCommand(TEXT("mapBookmark"));return PlanetFocusReply();})
                        [SNew(SBox).WidthOverride(36).HeightOverride(36)
                            [SNew(SImage).Image_Lambda([this]()->const FSlateBrush*{return ImageBrush(Bool(MapCell(),TEXT("bookmarked"))
                                ?TEXT("worldmap/rollover/button_bookmark_remove.png"):TEXT("worldmap/rollover/button_bookmark_add.png"));})]]]];
        Sidebar->AddSlot().AutoHeight().Padding(0,0,0,4)
            [SNew(SHorizontalBox).Visibility_Lambda([this](){return Bool(MapCell(),TEXT("owned"))&&Number(MapCell(),TEXT("kind"))!=101?EVisibility::Visible:EVisibility::Collapsed;})
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,2,0)
                    [PlanetButton(TEXT("Repair"),[this](){MapCommand(TEXT("mapRepair"));},[this,CanUse](){return CanUse()&&Bool(MapCell(),TEXT("canRepair"));})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(2,0,0,0)
                    [PlanetButton(TEXT("Abandon"),[this](){ConfirmMapAction(TEXT("MapAbandon"));},[this,CanUse](){return CanUse()&&Bool(MapCell(),TEXT("canAbandon"));})]];
        const auto Tabs=SNew(SHorizontalBox);
        for(int32 Tab=0;Tab<2;++Tab)
        {
            Tabs->AddSlot().FillWidth(1).Padding(2,0)
                [SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(1).HAlign(HAlign_Center)
                    .OnClicked_Lambda([this,Tab](){MapListTab=Tab;RefreshMapPlaces();return PlanetFocusReply();})
                    [SNew(STextBlock).Font(ButtonFont(10)).Text(FText::FromString(Tab==0?TEXT("My territory"):TEXT("Bookmarks")))
                        .ColorAndOpacity_Lambda([this,Tab](){return FSlateColor(MapListTab==Tab?Gold:White);})]];
        }
        Sidebar->AddSlot().AutoHeight().Padding(0,4,0,3)[Tabs];
        Sidebar->AddSlot().FillHeight(.38f)[SAssignNew(MapPlaces,SScrollBox)];
        RefreshMapPlaces();RecordLayoutProbe(TEXT("MapPlaces"),MapPlaces.ToSharedRef());
        Sidebar->AddSlot().AutoHeight().Padding(0,3,0,0)
            [SNew(SHorizontalBox).Visibility_Lambda([this](){return MapListTab==0&&Number(WorldMap,TEXT("ownedPages"),1)>1?EVisibility::Visible:EVisibility::Collapsed;})
                +SHorizontalBox::Slot().AutoWidth()[PlanetButton(TEXT("<"),[this](){MapOwnedPage=FMath::Max(0,MapOwnedPage-1);RequestMap();},[this](){return MapOwnedPage>0;})]
                +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [LiveText([this](){return Count(Number(WorldMap,TEXT("ownedPage"))+1)+TEXT(" / ")+Count(Number(WorldMap,TEXT("ownedPages"),1));},10)]
                +SHorizontalBox::Slot().AutoWidth()[PlanetButton(TEXT(">"),[this](){++MapOwnedPage;RequestMap();},[this](){return MapOwnedPage+1<Number(WorldMap,TEXT("ownedPages"),1);})]];
        return Wood(SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(10)[Sidebar],FMargin(9));
    }
    TSharedRef<SWidget> MapRoomDialog()
    {
        using namespace BYMUI;
        const auto Ready=[this](){return Bool(WorldMap,TEXT("available"));};
        const auto Jump=[this]()
        {
            if(!MapCanvas||!Bool(WorldMap,TEXT("available")))return;
            const int32 Width=BYMWorldMapViewRules::Dimension(WorldMap,TEXT("width"));
            const int32 Height=BYMWorldMapViewRules::Dimension(WorldMap,TEXT("height"));
            int32 X=0,Y=0;
            if(!MapJumpX||!MapJumpY||!BYMWorldMapViewRules::ParseCoordinate(MapJumpX->GetText().ToString().TrimStartAndEnd(),Width,X)
                ||!BYMWorldMapViewRules::ParseCoordinate(MapJumpY->GetText().ToString().TrimStartAndEnd(),Height,Y))
            {
                PlanetNotice=FString::Printf(TEXT("Use X from 0 to %d and Y from 0 to %d."),Width-1,Height-1);
                PlanetNoticeUntil=FPlatformTime::Seconds()+6.;return;
            }
            PlanetNotice.Empty();MapCenterX=X;MapCenterY=Y;bMapCentered=true;
            SelectedMapCellId=FString::Printf(TEXT("cell-%d-%d"),X,Y);
            if(MapDetails)MapDetails->ScrollToStart();
            MapCanvas->CenterOn(X,Y);
            if(FSlateApplication::IsInitialized())FSlateApplication::Get().SetKeyboardFocus(MapCanvas,EFocusCause::SetDirectly);
        };
        const auto CommitJump=[Jump](const FText&,ETextCommit::Type Method){if(Method==ETextCommit::OnEnter)Jump();};
        const auto Heading=SNew(STextBlock).Font(ButtonFont(18)).Text(FText::FromString(TEXT("World Map"))).ColorAndOpacity(Gold);
        RecordLayoutProbe(TEXT("Title"),Heading);
        const auto Navigation=SNew(SHorizontalBox);
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4,0,14,0)[Heading];
        Navigation->AddSlot().AutoWidth().Padding(0,0,10,0)[PlanetButton(TEXT("Find Base"),[this](){FindPlanetHome();},Ready)];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,4,0)[Text(TEXT("X"),11,White,true)];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(62)[SAssignNew(MapJumpX,SEditableTextBox).Font(Font(11)).IsEnabled_Lambda(Ready)
                .Text(FText::FromString(FString::FromInt(FMath::Max(0,MapCenterX)))).OnTextCommitted_Lambda(CommitJump)]];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(7,0,4,0)[Text(TEXT("Y"),11,White,true)];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(62)[SAssignNew(MapJumpY,SEditableTextBox).Font(Font(11)).IsEnabled_Lambda(Ready)
                .Text(FText::FromString(FString::FromInt(FMath::Max(0,MapCenterY)))).OnTextCommitted_Lambda(CommitJump)]];
        Navigation->AddSlot().AutoWidth().Padding(6,0)[PlanetButton(TEXT("Jump"),Jump,Ready)];
        Navigation->AddSlot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)
            [SNew(SOverlay)
                +SOverlay::Slot()[Image(TEXT("worldmap/hud/coordinates_background.png"),122,38)]
                +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(STextBlock).Font(ButtonFont(11)).ColorAndOpacity(White).Text_Lambda([this]()
                    {
                        if(!MapCanvas||!bMapCentered)return FText::FromString(TEXT("– , –"));
                        return FText::FromString(FString::Printf(TEXT("%d, %d"),MapCanvas->GetCenterX(),MapCanvas->GetCenterY()));
                    })]];
        const auto ZoomButton=[this,Ready](int32 Direction)
        {
            return SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(0).IsEnabled_Lambda(Ready)
                .ToolTipText(FText::FromString(Direction>0?TEXT("Zoom in"):TEXT("Zoom out")))
                .OnClicked_Lambda([this,Direction](){if(MapCanvas)MapCanvas->StepZoom(Direction);return PlanetFocusReply();})
                [Image(Direction>0?TEXT("worldmap/hud/options/button_zoom_in.png"):TEXT("worldmap/hud/options/button_zoom_out.png"),24,24)];
        };
        Navigation->AddSlot().AutoWidth().Padding(4,0,0,0)[ZoomButton(-1)];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(64).HAlign(HAlign_Center)
                [LiveText([this](){return FString::Printf(TEXT("%d%%"),FMath::RoundToInt(100.f*(MapCanvas?MapCanvas->GetZoom():MapZoom)));},11,Gold,true)]];
        Navigation->AddSlot().AutoWidth().Padding(0,0,8,0)[ZoomButton(1)];
        Navigation->AddSlot().AutoWidth().Padding(0,0,10,0)
            [SNew(SButton).ButtonStyle(&StoneStyle).IsFocusable(false).ContentPadding(0)
                .ToolTipText_Lambda([this](){return FText::FromString(bPlanetDetails?TEXT("Hide the territory panel"):TEXT("Show the territory panel"));})
                .OnClicked_Lambda([this](){bPlanetDetails=!bPlanetDetails;return PlanetFocusReply();})
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Image(TEXT("worldmap/hud/options/button_full_screen.png"),22,22)]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5,0,0,0)
                        [SNew(STextBlock).Font(ButtonFont(10)).ColorAndOpacity(White)
                            .Text_Lambda([this](){return FText::FromString(bPlanetDetails?TEXT("Hide panel"):TEXT("Show panel"));})]]];
        Navigation->AddSlot().AutoWidth().VAlign(VAlign_Center)
            [SNew(SBox).WidthOverride(30).HeightOverride(30)
                [SNew(SButton).ButtonStyle(&CloseStyle).IsFocusable(false).ContentPadding(0)
                    .ToolTipText(FText::FromString(TEXT("Close map (Esc)")))
                    .OnClicked_Lambda([this](){ClosePopup();FSlateApplication::Get().SetAllUserFocusToGameViewport();return FReply::Handled();})[SNew(SBox)]]];
        RecordLayoutProbe(TEXT("MapNavigation"),Navigation);
        FSlateFontInfo MapLabelFont=Font(10);MapLabelFont.OutlineSettings.OutlineSize=1;MapLabelFont.OutlineSettings.OutlineColor=FLinearColor::Black;
        const auto Canvas=SAssignNew(MapCanvas,SBYMWorldMap)
            .MapData_Lambda([this](){return WorldMap;}).SelectedCell_Lambda([this](){return SelectedMapCellId;})
            .BrushResolver([this](const FString& Path)->const FSlateBrush*{return ImageBrush(Path);}).LabelFont(MapLabelFont)
            .CenterX(FMath::Max(0,MapCenterX)).CenterY(FMath::Max(0,MapCenterY)).Zoom(MapZoom)
            .OnCellSelected_Lambda([this](const FString& Id){SelectMapCell(Id);})
            .OnViewChanged_Lambda([this](int32 X,int32 Y,float Zoom)
            {
                if(Popup!=TEXT("MapRoom")||!Bool(WorldMap,TEXT("available")))return;
                MapCenterX=X;MapCenterY=Y;MapZoom=Zoom;bMapCentered=true;RequestMap();
            });
        RecordLayoutProbe(TEXT("MapCanvas"),Canvas);
        const auto MapPanel=SNew(SOverlay)
            +SOverlay::Slot()[SNew(SBox).Visibility_Lambda([Ready](){return Ready()?EVisibility::SelfHitTestInvisible:EVisibility::HitTestInvisible;})[Canvas]]
            +SOverlay::Slot().Padding(12)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                    .Visibility_Lambda([Ready](){return Ready()?EVisibility::Collapsed:EVisibility::Visible;})
                    .HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [Wood(SNew(SBorder).BorderImage(ImageBrush(TEXT("source_client/shapes/1.png"))).Padding(18)
                        [LiveText([this](){const FString Reason=String(WorldMap,TEXT("reason"));return Reason.IsEmpty()?FString(TEXT("Loading the world map…")):Reason;},14,Ink,true,436)])]];
        const auto Footer=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,10,0)[PlanetButton(TEXT("Refresh"),[this](){RequestMap();})]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0,0,8,0)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
                    [LiveText([this]()
                    {
                        if(!PlanetNotice.IsEmpty()&&FPlatformTime::Seconds()<PlanetNoticeUntil)return PlanetNotice;
                        if(PC.IsValid()&&PC->IsCommandPending())return FString(TEXT("Waiting for the host…"));
                        return FString(TEXT("Drag or WASD to move    •    Wheel to zoom    •    Home to find base"));
                    },10,White,false,520)]]
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)
                [SNew(SBox).ToolTipText_Lambda([this](){return FText::FromString(String(WorldMap,TEXT("relocateReason")));})
                    [PlanetButton(TEXT("Relocate backyard"),[this](){ConfirmMapAction(TEXT("MapRelocate"));},
                        [this,Ready](){return Idle()&&Ready()&&Bool(WorldMap,TEXT("canRelocate"));})]]
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,5,0)[PlanetButton(TEXT("Rankings"),[this](){ShowPopup(TEXT("Rivals"));},[this](){return Idle();})]
            +SHorizontalBox::Slot().AutoWidth()[PlanetButton(TEXT("Enter Base"),[this]()
                {if(PC.IsValid())PC->ReturnHome();ClosePopup();FSlateApplication::Get().SetAllUserFocusToGameViewport();},[this](){return Idle();})];
        RecordLayoutProbe(TEXT("Actions"),Footer);
        const auto Body=SNew(SVerticalBox).Visibility_Lambda([this](){return IsPlanetConfirmation()?EVisibility::HitTestInvisible:EVisibility::SelfHitTestInvisible;})
            +SVerticalBox::Slot().AutoHeight()[PlanetBand(Navigation)]
            +SVerticalBox::Slot().FillHeight(1)
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[MapPanel]
                    +SHorizontalBox::Slot().AutoWidth()
                        [SNew(SBox).Visibility_Lambda([this](){return bPlanetDetails?EVisibility::Visible:EVisibility::Collapsed;})
                            .WidthOverride_Lambda([this](){return FOptionalSize(304.f*PlanetControlScale());})
                            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
                                [SNew(SBox).WidthOverride(304.f).HeightOverride_Lambda([this]()
                                    {return FOptionalSize(FMath::Max(1.f,ViewportHeight/PlanetControlScale()-112.f));})[PlanetSidebar()]]]]]
            +SVerticalBox::Slot().AutoHeight()[PlanetBand(Footer)];
        RecordLayoutProbe(TEXT("Body"),Body);
        const auto Screen=SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(.005f,.012f,.027f)).Padding(0)
            .Clipping(EWidgetClipping::ClipToBounds)
            .OnMouseButtonDown_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseButtonUp_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            .OnMouseDoubleClick_Lambda([](const FGeometry&,const FPointerEvent&){return FReply::Handled();})
            [SNew(SOverlay)+SOverlay::Slot()[Body]+SOverlay::Slot()[SAssignNew(PlanetModal,SBox).Visibility(EVisibility::Collapsed)]];
        BoardInputBlockers.Add(TWeakPtr<SWidget>(StaticCastSharedRef<SWidget>(Screen)));
        RecordLayoutProbe(TEXT("Frame"),Screen);RecordLayoutProbe(TEXT("PlanetScreen"),Screen);
        RecordLayoutProbe(TEXT("PlanetModal"),PlanetModal.ToSharedRef());
        return Screen;
    }
    bool RivalPageMatches()const
    {
        return BYMUI::Bool(Ladder,TEXT("ok"))&&BYMUI::Bool(Ladder,TEXT("beginnerOnly"))==bBeginnerRivals;
    }
    void ReceiveRivalsPage(const FString& Json)
    {
        const auto Response=BYMUI::Parse(Json);
        if(!Response)return;
        if(!BYMUI::Bool(Response,TEXT("ok")))
        {RivalsError=BYMUI::String(Response,TEXT("error"),TEXT("Unable to load rivals. Refresh to try again."));if(Popup==TEXT("Rivals"))bRefreshPopup=true;return;}
        // Stream2 remains reliable and bounded. An older filter response can
        // finish while the new request is queued; never show it in the other tab.
        if(BYMUI::Bool(Response,TEXT("beginnerOnly"))!=bBeginnerRivals)return;
        Ladder=Response;RivalsError.Empty();
        LadderPage=FMath::Max(0,static_cast<int32>(BYMUI::Number(Ladder,TEXT("page"))));
        if(Popup==TEXT("Rivals"))bRefreshPopup=true;
    }
    void RequestRivalsPage(int32 Page)
    {
        LadderPage=FMath::Clamp(Page,0,100000);RivalsError.Empty();
        if(PC.IsValid())PC->RequestLadder(LadderPage,bBeginnerRivals);
    }
    void SelectRivalsFilter(bool bBeginnerOnly)
    {
        bBeginnerRivals=bBeginnerOnly;LadderPage=0;RivalsError.Empty();
        RequestRivalsPage(0);bRefreshPopup=true;
    }
    FString RivalKindLabel(const TSharedPtr<FJsonObject>& Entry)const
    {
        using namespace BYMUI;
        const FString Kind=String(Entry,TEXT("id"))==String(Snapshot,TEXT("selfId"))?TEXT("Your yard")
            :Bool(Entry,TEXT("beginnerRival"))?TEXT("Beginner rival - Pokeys only")
            :Bool(Entry,TEXT("bot"))?(Bool(Entry,TEXT("activeBot"))?TEXT("Rival bot"):TEXT("Dormant rival bot")):TEXT("Player");
        return Kind+TEXT(" | Level ")+Count(Number(Entry,TEXT("level"),1))+TEXT(" | Town Hall ")+Count(Number(Entry,TEXT("townHall"),1));
    }
    FString RivalsEmptyText()const
    {
        if(!RivalsError.IsEmpty())return RivalsError;
        if(!RivalPageMatches())return TEXT("Loading rivals...");
        return bBeginnerRivals?TEXT("No beginner rivals are active on this host."):TEXT("No rivals are available yet.");
    }
    void ScoutRankedYard(const FString& Id)
    {
        if(!RivalPageMatches()||Id.IsEmpty()||!PC.IsValid())return;
        bool Found=false;
        for(const auto& Value:BYMUI::Array(Ladder,TEXT("entries")))
            if(BYMUI::String(Value->AsObject(),TEXT("id"))==Id){Found=true;break;}
        if(!Found)return;
        PC->ViewYard(Id);ClosePopup();
    }
    TSharedRef<SWidget> RivalsDialog()
    {
        using namespace BYMUI;TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Rankings"));
        const auto All=Button(bBeginnerRivals?TEXT("All rivals"):TEXT("[ All rivals ]"),[this](){SelectRivalsFilter(false);});
        const auto Beginners=Button(bBeginnerRivals?TEXT("[ Beginner rivals ]"):TEXT("Beginner rivals"),[this](){SelectRivalsFilter(true);});
        const auto Filters=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,4,0)[All]
            +SHorizontalBox::Slot().FillWidth(1).Padding(4,0,0,0)[Beginners];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)[Filters];
        const auto Description=Text(bBeginnerRivals
            ?TEXT("Starter rivals remain low level and train only Pokeys. Scout a yard, then choose Attack. Normal damage protection still applies.")
            :TEXT("Scout a rival's yard, then choose Attack. Players and bots share the same RP ladder. Beginner rivals are available in the other tab."),11,Muted,false,700);
        Body->AddSlot().AutoHeight().Padding(0,0,0,10)[Description];
        TSharedRef<SScrollBox> Scroll=SNew(SScrollBox);
        const bool Current=RivalPageMatches();
        if(Current)for(const auto& V:Array(Ladder,TEXT("entries")))
        {
            const auto E=V->AsObject();const FString Id=String(E,TEXT("id"));const bool Self=Id==String(Snapshot,TEXT("selfId"));
            const auto Scout=Button(Self?TEXT("Home"):TEXT("Scout"),[this,Id](){ScoutRankedYard(Id);});
            const auto Kind=Text(RivalKindLabel(E),10,Muted,false,300);
            const auto Row=SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(.80f,.75f,.56f)).Padding(10)
                [SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth().Padding(0,0,12,0).VAlign(VAlign_Center)[Text(TEXT("#")+Count(Number(E,TEXT("rank"))),15,Ink,true)]
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
                        [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight()[Text(String(E,TEXT("name")),14,Ink,true,300)]
                            +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)[Kind]
                            +SVerticalBox::Slot().AutoHeight()[LiveText([this,E](){const double T=Number(E,TEXT("shieldUntil"))-ServerNow();return T>0?TEXT("Protected for ")+Duration(T):TEXT("Open to invasion");},10,Muted)]]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0)[Text(Count(Number(E,TEXT("rp")))+TEXT(" RP"),12,Ink,true)]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Scout]];
            Scroll->AddSlot().Padding(0,0,0,6)[Row];
            RecordLayoutProbe(FName(*(TEXT("RivalScout_")+Id)),Scout);RecordLayoutProbe(FName(*(TEXT("RivalKind_")+Id)),Kind);
        }
        if(!Current||Array(Ladder,TEXT("entries")).IsEmpty())Scroll->AddSlot()[Text(RivalsEmptyText(),13,Muted,false,680)];
        Body->AddSlot().FillHeight(1)[Scroll];
        const auto Previous=Button(TEXT("Previous"),[this](){RequestRivalsPage(LadderPage-1);},[this](){return RivalPageMatches()&&LadderPage>0;});
        const auto Refresh=Button(TEXT("Refresh"),[this](){RequestRivalsPage(LadderPage);});
        const auto Next=Button(TEXT("Next"),[this](){RequestRivalsPage(LadderPage+1);},[this](){return RivalPageMatches()&&LadderPage+1<Number(Ladder,TEXT("totalPages"),1);});
        const auto Pager=SNew(SHorizontalBox)+SHorizontalBox::Slot().AutoWidth()[Previous]
            +SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Text(Current?TEXT("Page ")+Count(Number(Ladder,TEXT("page"))+1)+TEXT(" / ")+Count(Number(Ladder,TEXT("totalPages"),1)):TEXT("Loading..."),11)]
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,6,0)[Refresh]+SHorizontalBox::Slot().AutoWidth()[Next];
        Body->AddSlot().AutoHeight().Padding(0,10,0,0)[Pager];
        RecordLayoutProbe(TEXT("RivalsFilters"),Filters);RecordLayoutProbe(TEXT("RivalsAll"),All);RecordLayoutProbe(TEXT("RivalsBeginner"),Beginners);
        RecordLayoutProbe(TEXT("RivalsDescription"),Description);RecordLayoutProbe(TEXT("RivalsList"),Scroll);RecordLayoutProbe(TEXT("RivalsPager"),Pager);
        RecordLayoutProbe(TEXT("RivalsPrevious"),Previous);RecordLayoutProbe(TEXT("RivalsNext"),Next);RecordLayoutProbe(TEXT("RivalsRefresh"),Refresh);
        return Frame(Body,740,570);
    }
    FString BattleResultResourceName(int32 Index)const
    {
        if(Index<0||Index>=4)return FString();
        const TCHAR* Surface[]={TEXT("Twigs"),TEXT("Pebbles"),TEXT("Putty"),TEXT("Goo")};
        const TCHAR* InfernoNames[]={TEXT("Bones"),TEXT("Coal"),TEXT("Sulfur"),TEXT("Magma")};
        return BYMUI::Bool(BYMUI::Object(Snapshot,TEXT("lastBattle")),TEXT("inferno"))?InfernoNames[Index]:Surface[Index];
    }
    FString BattleResultLootCaption()const
    {
        // The host records the attacker's accepted loot. Original Inferno
        // bonuses and storage limits mean this is not a defender-loss ledger.
        return BYMUI::String(BYMUI::Object(Snapshot,TEXT("lastBattle")),TEXT("role"))==TEXT("defender")
            ?TEXT("Enemy loot"):TEXT("Resources captured");
    }
    FString BattleResultOutcome()const
    {
        using namespace BYMUI;const auto Result=Object(Snapshot,TEXT("lastBattle"));
        if(Bool(Result,TEXT("inferno"))&&Bool(Result,TEXT("wild")))
            return Bool(Result,TEXT("won"))
                ?TEXT("Moloch's camp rebuilds one hour after its defeat. Collected loot is kept. No RP was awarded.")
                :TEXT("Damage to this camp is retained. Collected loot is kept. No RP was awarded.");
        if(!Bool(Result,TEXT("contested")))return TEXT("No combat took place. No RP was awarded.");
        if(Bool(Result,TEXT("inferno")))return TEXT("Damage protection was updated for the defending Inferno yard. RP was applied to the main account rankings.");
        return !String(Result,TEXT("mapCellId")).IsEmpty()?TEXT("The host has updated the world map and battle result."):TEXT("The defending yard now has damage protection.");
    }
    TSharedRef<SWidget> BattleResultDialog()
    {
        using namespace BYMUI;const auto Result=Object(Snapshot,TEXT("lastBattle"));
        const bool Contested=Bool(Result,TEXT("contested"));const bool Won=Bool(Result,TEXT("won"));
        const bool MapBattle=!String(Result,TEXT("mapCellId")).IsEmpty();
        TSharedRef<SVerticalBox> Body=DialogBody(Contested?(Won?TEXT("Victory!"):TEXT("Defeat")):TEXT("Attack ended"));
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(5,12)[Text(String(Result,TEXT("reason")),15,Ink,true,482)];
        if(MapBattle)
        {
            const FString Territory=String(Result,TEXT("territoryName"),TEXT("Territory"));
            const FString Outcome=Bool(Result,TEXT("captured"))?Territory+TEXT(" captured. Its range and benefits now belong to you.")
                :Number(Result,TEXT("territoryKind"))==1&&Won?Territory+TEXT(" destroyed. The wild outpost returns after three days.")
                :Number(Result,TEXT("territoryKind"))==101?TEXT("Backyards remain with their owner."):TEXT("Territory was not captured.");
            Details->AddSlot().AutoHeight().Padding(5,8)[Text(Outcome,12,Ink,true,482)];
        }
        const auto Loot=Object(Result,TEXT("loot"));
        Details->AddSlot().AutoHeight().Padding(5,10)[Text(BattleResultLootCaption(),15,Ink,true,482)];
        const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        for(int32 I=0;I<4;++I)Details->AddSlot().AutoHeight().Padding(10,4)[Text(BattleResultResourceName(I)+TEXT(": ")+Count(Number(Loot,Keys[I])),13,BYMUI::Ink,false,482)];
        Details->AddSlot().AutoHeight().Padding(5,12)[Text(TEXT("Your ranking: ")+Count(Number(Home(),TEXT("rp")))+TEXT(" RP"),14,Ink,true,482)];
        Details->AddSlot().AutoHeight()[Text(BattleResultOutcome(),11,Muted,false,482)];
        Body->AddSlot().FillHeight(1)[SNew(SScrollBox)+SScrollBox::Slot()[Details]];
        const auto Actions=SNew(SHorizontalBox);
        Actions->AddSlot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Return home"),[this](){if(PC.IsValid()&&PC->ReturnHomeFromBattleResult())ClosePopup();})];
        if(MapBattle&&Bool(Result,TEXT("captured")))
        {
            const FString CellId=String(Result,TEXT("mapCellId"));
            Actions->AddSlot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("View territory"),[this,CellId]()
            {const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("cell"),CellId);Command(TEXT("mapInspect"),Request);})];
        }
        Body->AddSlot().AutoHeight()[Actions];
        return Frame(Body,550,470);
    }
    // The worldserver view is local to the authenticated listen host. No admin
    // snapshot or command goes through the gameplay RPC/snapshot channels.
    bool AdminAvailable()const
    {
#if WITH_DEV_AUTOMATION_TESTS
        if(AdminFixtureAction)return bAdminFixtureEligible;
#endif
        return PC.IsValid()&&PC->CanUseHostAdmin();
    }
    FString AdminCounterText()const
    {
        using namespace BYMUI;
        if(!AdminSnapshot)return TEXT("Players online: connecting to host...");
        return TEXT("Players online: ")+Count(Number(AdminSnapshot,TEXT("online")))+TEXT(" / ")+Count(Number(AdminSnapshot,TEXT("maxPlayers")))
            +TEXT("     Rival bots: ")+Count(Number(AdminSnapshot,TEXT("bots")));
    }
    FString AdminStatusText()const
    {
        using namespace BYMUI;if(!AdminSnapshot)return AdminError;
        FString Result=TEXT("Uptime ")+Duration(Number(AdminSnapshot,TEXT("uptime")))+TEXT("  |  Accounts ")+Count(Number(AdminSnapshot,TEXT("accounts")))
            +TEXT("  |  ")+(Bool(AdminSnapshot,TEXT("joinsLocked"))?TEXT("New logins locked"):TEXT("New logins open"));
        Result+=TEXT("\nNext autosave: ")+Duration(Number(AdminSnapshot,TEXT("nextSaveIn")));
        const FString Error=String(AdminSnapshot,TEXT("saveError"));
        if(!Error.IsEmpty())Result+=TEXT("  |  Save error: ")+Error.Left(256);
        if(!AdminError.IsEmpty())Result+=TEXT("\n")+AdminError;
        return Result;
    }
    FString AdminRosterText()const
    {
        using namespace BYMUI;TArray<FString> Lines;int32 Counted=0;
        for(const auto& Value:Array(AdminSnapshot,TEXT("players")))
        {
            if(!Value||Value->Type!=EJson::Object)continue;
            if(++Counted>1000)break;
            const auto Player=Value->AsObject();
            Lines.Add(String(Player,TEXT("username"),TEXT("Player")).Left(24)+TEXT("  -  ")+Duration(Number(Player,TEXT("connectedSeconds"))));
        }
        return Lines.IsEmpty()?TEXT("No authenticated players online."):FString::Join(Lines,TEXT("\n"));
    }
    bool AdminEventVisible(const TSharedPtr<FJsonObject>& Event)const
    {
        using namespace BYMUI;if(!Event||Number(Event,TEXT("sequence"))<=AdminClearSequence)return false;
        const FString Category=String(Event,TEXT("category"));
        if(AdminFilter==1)return Category==TEXT("player");
        if(AdminFilter==2)return Category!=TEXT("player")&&Category!=TEXT("bot");
        if(AdminFilter==3)return Category==TEXT("bot");
        return true;
    }
    FString AdminEventText(const TSharedPtr<FJsonObject>& Event)const
    {
        using namespace BYMUI;const int64 Seconds=FMath::Max<int64>(0,static_cast<int64>(Number(Event,TEXT("time"))));
        const FString Actor=String(Event,TEXT("actor")).Left(48);
        return FString::Printf(TEXT("%02d:%02d:%02d"),static_cast<int32>((Seconds/3600)%24),static_cast<int32>((Seconds/60)%60),static_cast<int32>(Seconds%60))
            +TEXT("  ")+String(Event,TEXT("category"),TEXT("server")).Left(16)+TEXT("  ")
            +(Actor.IsEmpty()?FString():Actor+TEXT(": "))+String(Event,TEXT("message")).Left(512);
    }
    void RefreshAdminActivity(bool bForce=false)
    {
        using namespace BYMUI;if(!AdminFeed||bAdminFeedPaused)return;
        const int64 Latest=static_cast<int64>(Number(AdminSnapshot,TEXT("latestSequence")));
        if(!bForce&&AdminRenderedSequence==Latest)return;
        const float Offset=AdminFeed->GetScrollOffset();AdminFeed->ClearChildren();
        TArray<TSharedPtr<FJsonObject>> Rows;
        for(const auto& Value:Array(AdminSnapshot,TEXT("events")))
            if(Value&&Value->Type==EJson::Object&&AdminEventVisible(Value->AsObject()))Rows.Add(Value->AsObject());
        const int32 First=FMath::Max(0,Rows.Num()-200);
        if(First>0)AdminFeed->AddSlot().Padding(4)[Text(TEXT("Showing the latest 200 matching events. Older events remain in the host's bounded session history."),10,Muted,false,590)];
        else if(Number(AdminSnapshot,TEXT("firstSequence"))>AdminClearSequence+1)
            AdminFeed->AddSlot().Padding(4)[Text(TEXT("Earlier session events are outside this live window. Only the latest retained activity is shown."),10,Muted,false,590)];
        if(Rows.IsEmpty())AdminFeed->AddSlot().Padding(4)[Text(TEXT("Waiting for activity. Times are UTC. Clearing this view never removes host history."),11,Muted,false,590)];
        for(int32 I=First;I<Rows.Num();++I)
        {
            const FString Category=String(Rows[I],TEXT("category"));
            const FLinearColor Color=Category==TEXT("error")?Red:Category==TEXT("admin")?Green:Ink;
            AdminFeed->AddSlot().Padding(4,2)[Text(AdminEventText(Rows[I]),10,Color,false,590)];
        }
        AdminRenderedSequence=Latest;
        if(bAdminAutoScroll)AdminFeed->ScrollToEnd();else AdminFeed->SetScrollOffset(Offset);
    }
    void SetAdminFilter(int32 Filter)
    {AdminFilter=FMath::Clamp(Filter,0,3);RefreshAdminActivity(true);}
    void ToggleAdminFeedPause()
    {bAdminFeedPaused=!bAdminFeedPaused;if(!bAdminFeedPaused)RefreshAdminActivity(true);}
    void ClearAdminActivity()
    {
        AdminClearSequence=static_cast<int64>(BYMUI::Number(AdminSnapshot,TEXT("latestSequence")));
        if(AdminFeed)AdminFeed->ClearChildren();AdminRenderedSequence=-1;RefreshAdminActivity(true);
    }
    void ReceiveAdminSnapshot(const FString& JsonText)
    {
        const auto State=BYMUI::Parse(JsonText);
        if(!State||!BYMUI::Bool(State,TEXT("ok")))
        {AdminError=State?BYMUI::String(State,TEXT("error"),TEXT("Host status unavailable.")):TEXT("The host returned an invalid status response.");return;}
        AdminSnapshot=State;AdminError.Empty();RefreshAdminActivity();
    }
    void PollAdminSnapshot()
    {
        if(Popup!=TEXT("ServerAdmin"))return;
        if(!AdminAvailable()){ClosePopup();return;}
        const double Now=FPlatformTime::Seconds();if(Now<NextAdminPoll)return;
        NextAdminPoll=Now+1.0;
#if WITH_DEV_AUTOMATION_TESTS
        if(AdminFixtureAction)return;
#endif
        ReceiveAdminSnapshot(PC->GetHostAdminSnapshot());
    }
    void AdminRecallCommand(int32 Direction)
    {
        if(!AdminAvailable()||!AdminInput||AdminHistory.IsEmpty())return;
        if(AdminHistoryIndex==AdminHistory.Num())AdminDraft=AdminInput->GetText().ToString();
        AdminHistoryIndex=FMath::Clamp(AdminHistoryIndex+Direction,0,AdminHistory.Num());
        AdminInput->SetText(FText::FromString(AdminHistoryIndex==AdminHistory.Num()?AdminDraft:AdminHistory[AdminHistoryIndex]));
    }
    void RunAdminCommand(const FString& Input)
    {
        if(!AdminAvailable())return;
        const FString CommandText=Input.TrimStartAndEnd();
        if(CommandText.IsEmpty())return;
        if(CommandText.Len()>512){AdminCommandResult=TEXT("Commands must be no longer than 512 characters.");bAdminCommandFailed=true;return;}
        for(const TCHAR C:CommandText)if(C<32||C==127)
        {AdminCommandResult=TEXT("Enter one command on a single line.");bAdminCommandFailed=true;return;}
        if(AdminHistory.IsEmpty()||AdminHistory.Last()!=CommandText)AdminHistory.Add(CommandText);
        if(AdminHistory.Num()>64)AdminHistory.RemoveAt(0,AdminHistory.Num()-64);
        AdminHistoryIndex=AdminHistory.Num();AdminDraft.Empty();
        FString Response;
#if WITH_DEV_AUTOMATION_TESTS
        if(AdminFixtureAction){*AdminFixtureAction=CommandText;Response=AdminFixtureResponse;}
        else
#endif
        Response=PC->ExecuteHostAdminCommand(CommandText);
        const auto Result=BYMUI::Parse(Response);bAdminCommandFailed=!BYMUI::Bool(Result,TEXT("ok"));
        AdminCommandResult=TEXT("> ")+CommandText+TEXT("\n")+(Result?BYMUI::String(Result,bAdminCommandFailed?TEXT("error"):TEXT("message"),TEXT("Command completed.")):TEXT("Invalid host command response."));
        AdminCommandResult=AdminCommandResult.Left(8192);
        if(AdminInput)AdminInput->SetText(FText::GetEmpty());NextAdminPoll=0;
        if(AdminAvailable()&&AdminInput&&FSlateApplication::IsInitialized())FSlateApplication::Get().SetKeyboardFocus(AdminInput,EFocusCause::SetDirectly);
    }
    TSharedRef<SWidget> AdminButton(const FString& Label,TFunction<void()> Action)
    {
        return SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(7,6)).IsFocusable(false)
            .IsEnabled_Lambda([this](){return AdminAvailable();})
            .OnClicked_Lambda([Action](){Action();return FReply::Handled();})
            [SNew(STextBlock).Text(FText::FromString(Label)).Font(BYMUI::ButtonFont(11)).ColorAndOpacity(BYMUI::White).Justification(ETextJustify::Center)];
    }
    TSharedRef<SWidget> AdminDialog()
    {
        using namespace BYMUI;
        if(!AdminAvailable())return SNullWidget::NullWidget;
        const auto Body=DialogBody(TEXT("WORLD SERVER"));
        const auto Counter=LiveText([this](){return AdminCounterText();},16,Ink,true,820);
        const auto Status=LiveText([this](){return AdminStatusText();},10,Muted,false,820);
        Body->AddSlot().AutoHeight().Padding(3,0,3,5)[Counter];
        Body->AddSlot().AutoHeight().Padding(3,0,3,7)[SNew(SBox).HeightOverride(40)[SNew(SScrollBox)+SScrollBox::Slot()[Status]]];
        const auto Filters=SNew(SHorizontalBox);
        const TCHAR* Names[]={TEXT("All"),TEXT("Players"),TEXT("Server"),TEXT("Bots")};
        for(int32 I=0;I<4;++I)
            Filters->AddSlot().AutoWidth().Padding(0,0,4,0)[SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(8,6)).IsFocusable(false)
                .OnClicked_Lambda([this,I](){SetAdminFilter(I);return FReply::Handled();})
                [SNew(STextBlock).Text_Lambda([this,I,Label=FString(Names[I])](){return FText::FromString(AdminFilter==I?TEXT("[ ")+Label+TEXT(" ]"):Label);})
                    .Font(ButtonFont(11)).ColorAndOpacity(White)]];
        const auto Pause=SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(8,6)).IsFocusable(false)
            .OnClicked_Lambda([this](){ToggleAdminFeedPause();return FReply::Handled();})
            [SNew(STextBlock).Text_Lambda([this](){return FText::FromString(bAdminFeedPaused?TEXT("Resume feed"):TEXT("Pause feed"));}).Font(ButtonFont(11)).ColorAndOpacity(White)];
        Filters->AddSlot().AutoWidth().Padding(4,0)[Pause];
        Filters->AddSlot().AutoWidth().Padding(4,0)[SNew(SCheckBox).IsChecked_Lambda([this](){return bAdminAutoScroll?ECheckBoxState::Checked:ECheckBoxState::Unchecked;})
            .OnCheckStateChanged_Lambda([this](ECheckBoxState State){bAdminAutoScroll=State==ECheckBoxState::Checked;if(bAdminAutoScroll&&AdminFeed)AdminFeed->ScrollToEnd();})
            [Text(TEXT("Follow latest"),10)]];
        const auto Clear=AdminButton(TEXT("Clear view"),[this](){ClearAdminActivity();});
        Filters->AddSlot().FillWidth(1).HAlign(HAlign_Right)[Clear];
        Body->AddSlot().AutoHeight().Padding(0,0,0,6)[Filters];
        const auto Activity=SAssignNew(AdminFeed,SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always);
        const auto Roster=LiveText([this](){return AdminRosterText();},10,Ink,false,172);
        const auto Main=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(.94f,.92f,.80f,1)).Padding(3)[Activity]]
            +SHorizontalBox::Slot().AutoWidth().Padding(10,0,0,0)[SNew(SBox).WidthOverride(184)
                [SNew(SVerticalBox)+SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)[Text(TEXT("ONLINE PLAYERS"),11,Ink,true)]
                +SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Roster]]]];
        Body->AddSlot().FillHeight(1)[Main];
        const auto Result=SNew(STextBlock).Text_Lambda([this](){return FText::FromString(AdminCommandResult.IsEmpty()?TEXT("Type help for commands. Account names match exactly; use ban, tempban, kick or unban to manage access."):AdminCommandResult);})
            .Font(Font(10)).ColorAndOpacity_Lambda([this](){return bAdminCommandFailed?Red:Ink;})
            .AutoWrapText(false).WrapTextAt(814.f).WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
        Body->AddSlot().AutoHeight().Padding(0,7,0,5)[SNew(SBox).HeightOverride(90)[SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Result]]];
        const auto Input=SAssignNew(AdminInput,SEditableTextBox).Font(Font(12)).Padding(7).ClearKeyboardFocusOnCommit(false).HintText(FText::FromString(TEXT("Enter a host command...")))
            .OnTextCommitted_Lambda([this](const FText& Value,ETextCommit::Type Commit){if(Commit==ETextCommit::OnEnter)RunAdminCommand(Value.ToString());})
            .OnKeyDownHandler_Lambda([this](const FGeometry&,const FKeyEvent& Event)
            {if(Event.GetKey()==EKeys::Up){AdminRecallCommand(-1);return FReply::Handled();}if(Event.GetKey()==EKeys::Down){AdminRecallCommand(1);return FReply::Handled();}return FReply::Unhandled();});
        const auto Run=AdminButton(TEXT("Run"),[this](){if(AdminInput)RunAdminCommand(AdminInput->GetText().ToString());});
        Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)+SHorizontalBox::Slot().FillWidth(1)[Input]+SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)[Run]];
        const auto Shortcuts=SNew(SHorizontalBox);
        for(const TCHAR* Label:{TEXT("help"),TEXT("status"),TEXT("players"),TEXT("bans"),TEXT("save")})
        {const FString CommandText(Label);Shortcuts->AddSlot().FillWidth(1).Padding(0,5,4,0)[AdminButton(CommandText,[this,CommandText](){RunAdminCommand(CommandText);})];}
        Body->AddSlot().AutoHeight()[Shortcuts];
        RecordLayoutProbe(TEXT("AdminCounter"),Counter);RecordLayoutProbe(TEXT("AdminStatus"),Status);
        RecordLayoutProbe(TEXT("AdminFilters"),Filters);RecordLayoutProbe(TEXT("AdminFeed"),Activity);RecordLayoutProbe(TEXT("AdminRoster"),Main);
        RecordLayoutProbe(TEXT("AdminResult"),Result);RecordLayoutProbe(TEXT("AdminInput"),Input);RecordLayoutProbe(TEXT("AdminRun"),Run);RecordLayoutProbe(TEXT("AdminShortcuts"),Shortcuts);
        RefreshAdminActivity(true);
        return Frame(Body,900,690);
    }

    bool MenuIsHost()const
    {
#if WITH_DEV_AUTOMATION_TESTS
        if(MenuFixtureAction)return bMenuFixtureHost;
#endif
        return PC.IsValid()&&PC->IsHost();
    }
    void MenuSessionAction(bool bExitGame)
    {
#if WITH_DEV_AUTOMATION_TESTS
        // Native pointer tests invoke the production button's callback while
        // replacing only the final travel/quit side effect.
        if(MenuFixtureAction){*MenuFixtureAction=bExitGame?TEXT("exitGame"):TEXT("leaveServer");return;}
#endif
        if(!PC.IsValid())return;
        if(bExitGame)
        {
            MenuExitError.Empty();
            if(!PC->ExitGame())MenuExitError=PC->StatusMessage;
        }
        else PC->LeaveServer();
    }
    TSharedRef<SWidget> MenuSessionButton(const FString& Label,bool bExitGame)
    {
        // Session actions must remain usable while waiting for a game command
        // or a failed connection. They intentionally do not use Button's Idle gate.
        return SNew(SButton).ButtonStyle(&StoneStyle).ContentPadding(FMargin(10,7)).IsFocusable(false)
            .OnClicked_Lambda([this,bExitGame](){MenuSessionAction(bExitGame);return FReply::Handled();})
            [SNew(STextBlock).Text(FText::FromString(Label)).Font(BYMUI::ButtonFont()).ColorAndOpacity(BYMUI::White).Justification(ETextJustify::Center)];
    }
    TSharedRef<SWidget> MenuDialog()
    {
        TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Backyard Monsters NXT"));
        const TSharedRef<SWidget> ExitError=LiveText([this](){return MenuExitError;},11,BYMUI::Red,false,440);
        const TSharedRef<SScrollBox> ErrorScroll=SNew(SScrollBox)+SScrollBox::Slot()[ExitError];
        Body->AddSlot().AutoHeight().Padding(0,0,0,8)
            [SNew(SBox).MaxDesiredHeight(60).Visibility_Lambda([this](){return MenuExitError.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible;})[ErrorScroll]];
        RecordLayoutProbe(TEXT("MenuError"),ErrorScroll);
        TSharedRef<SVerticalBox> Details=SNew(SVerticalBox);
        Details->AddSlot().AutoHeight().Padding(0,4)[LiveText([this]()
        {
            const FString HostVersion=BYMUI::String(Snapshot,TEXT("runtimeVersion"),TEXT("not reported by host"));
            return FString::Printf(TEXT("Client %s | Host %s"),BYMBuildInfo::Version(),*HostVersion);
        },10,BYMUI::Muted,false,440)];
        Details->AddSlot().AutoHeight().Padding(0,10)[Text(TEXT("WASD or arrow keys: pan\nMouse wheel: zoom\nRight or middle drag: pan\nEscape: cancel placement"),13,BYMUI::Ink,false,440)];
        Details->AddSlot().AutoHeight().Padding(0,4)[Text(MenuIsHost()?TEXT("Stopping or exiting this host disconnects its players."):TEXT("Your progress stays with the host when you leave."),11,BYMUI::Muted,false,440)];
        const TSharedRef<SScrollBox> Information=SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)+SScrollBox::Slot()[Details];
        Body->AddSlot().FillHeight(1).Padding(0,0,0,10)[Information];
        TSharedRef<SVerticalBox> Actions=SNew(SVerticalBox);
        const TSharedRef<SWidget> Return=Button(TEXT("Return to yard"),[this](){if(PC.IsValid())PC->ReturnHome();ClosePopup();});
        const TSharedRef<SWidget> Store=Button(TEXT("General Store"),[this](){ShowPopup(TEXT("Store"));},[this](){return ViewingOwnYard()&&!Battle();});
        const TSharedRef<SWidget> Leave=MenuSessionButton(MenuIsHost()?TEXT("Stop host and return to menu"):TEXT("Log out"),false);
        const TSharedRef<SWidget> Exit=MenuSessionButton(TEXT("Exit Game"),true);
        Actions->AddSlot().AutoHeight().Padding(0,4)[Return];
        Actions->AddSlot().AutoHeight().Padding(0,4)[Store];
        if(CarnageEvent())
        {
            const auto Events=Button(TEXT("Events"),[this](){OpenCarnage();},[this](){return !Battle();});
            Actions->AddSlot().AutoHeight().Padding(0,4)[Events];RecordLayoutProbe(TEXT("MenuEvents"),Events);
        }
        if(Inferno())
        {
            const auto Cavern=Button(TEXT("Inferno Cavern"),[this](){ShowPopup(TEXT("Inferno"));},[this](){return !Battle();});
            Actions->AddSlot().AutoHeight().Padding(0,4)[Cavern];RecordLayoutProbe(TEXT("MenuInferno"),Cavern);
        }
        if(AdminAvailable())
        {
            const auto Admin=AdminButton(TEXT("Server Admin"),[this](){ShowPopup(TEXT("ServerAdmin"));});
            Actions->AddSlot().AutoHeight().Padding(0,4)[Admin];RecordLayoutProbe(TEXT("MenuAdmin"),Admin);
        }
        Actions->AddSlot().AutoHeight().Padding(0,4)[Leave];
        Actions->AddSlot().AutoHeight().Padding(0,4)[Exit];
        Body->AddSlot().AutoHeight()[Actions];
        RecordLayoutProbe(TEXT("MenuInformation"),Information);RecordLayoutProbe(TEXT("Actions"),Actions);
        RecordLayoutProbe(TEXT("MenuReturn"),Return);RecordLayoutProbe(TEXT("MenuStore"),Store);
        RecordLayoutProbe(TEXT("MenuLeave"),Leave);RecordLayoutProbe(TEXT("MenuExit"),Exit);
        return Frame(Body,520,(AdminAvailable()?590:540)+(Inferno()?52:0)+(CarnageEvent()?52:0));
    }
#if WITH_DEV_AUTOMATION_TESTS
public:
    void PrepareMapLayoutFixture(bool bLongText,bool bLocked)
    {
        using namespace BYMUI;
        PrepareEconomyLayoutFixture(false);MapCenterX=250;MapCenterY=250;MapZoom=.75f;bMapCentered=true;
        WorldMap=MakeShared<FJsonObject>();WorldMap->SetBoolField(TEXT("available"),!bLocked);
        WorldMap->SetStringField(TEXT("selfId"),TEXT("fixture"));WorldMap->SetNumberField(TEXT("width"),500);WorldMap->SetNumberField(TEXT("height"),500);
        WorldMap->SetNumberField(TEXT("homeX"),250);WorldMap->SetNumberField(TEXT("homeY"),250);WorldMap->SetNumberField(TEXT("now"),100);
        WorldMap->SetStringField(TEXT("homeCellId"),TEXT("cell-250-250"));
        WorldMap->SetStringField(TEXT("reason"),bLocked?TEXT("Complete your Map Room to explore the world map. ")+FString::ChrN(160,TEXT('W')):FString());
        TArray<TSharedPtr<FJsonValue>> Cells,Owned,Bookmarks;
        for(int32 Y=241;Y<=259;++Y)for(int32 X=241;X<=259;++X)
        {
            const auto Cell=MakeShared<FJsonObject>();Cell->SetStringField(TEXT("id"),FString::Printf(TEXT("cell-%d-%d"),X,Y));
            Cell->SetNumberField(TEXT("x"),X);Cell->SetNumberField(TEXT("y"),Y);Cell->SetNumberField(TEXT("kind"),100);Cell->SetNumberField(TEXT("terrain"),47+(X+Y)%22);
            if(X==250&&Y==250)
            {
                Cell->SetNumberField(TEXT("kind"),101);Cell->SetStringField(TEXT("ownerId"),TEXT("fixture"));Cell->SetStringField(TEXT("ownerName"),TEXT("Your backyard"));
                Cell->SetBoolField(TEXT("owned"),true);Cell->SetNumberField(TEXT("range"),10);Owned.Add(MakeShared<FJsonValueObject>(Cell));
            }
            if(X==253&&Y==250)
            {
                Cell->SetNumberField(TEXT("kind"),103);Cell->SetNumberField(TEXT("level"),40);Cell->SetNumberField(TEXT("range"),15);
                Cell->SetStringField(TEXT("name"),bLongText?TEXT("An exceptionally long localized stronghold name which must wrap inside the details panel"):TEXT("Stronghold"));
                Cell->SetStringField(TEXT("ownerId"),TEXT("rival"));Cell->SetStringField(TEXT("ownerName"),bLongText?FString::ChrN(120,TEXT('W')):TEXT("Rival bot"));
                Cell->SetNumberField(TEXT("monsterBonus"),20);Cell->SetNumberField(TEXT("towerBonus"),20);Cell->SetNumberField(TEXT("damageReduction"),35);
                Cell->SetNumberField(TEXT("attackRevision"),7);Cell->SetBoolField(TEXT("canAttack"),true);Cell->SetBoolField(TEXT("canScout"),true);
                Cell->SetObjectField(TEXT("attackCost"),Parse(TEXT("{\"twigs\":10000,\"pebbles\":10000,\"putty\":10000,\"goo\":10000}")));
                Cell->SetStringField(TEXT("reason"),bLongText?FString::ChrN(160,TEXT('W')):TEXT("Capture this stronghold to extend your territory."));
                SelectedMapCellId=String(Cell,TEXT("id"));WorldMap->SetObjectField(TEXT("selected"),Cell);Bookmarks.Add(MakeShared<FJsonValueObject>(Cell));
            }
            if(X==248&&Y==249){Cell->SetNumberField(TEXT("kind"),102);Cell->SetNumberField(TEXT("level"),20);}
            if(X==252&&Y==250){Cell->SetNumberField(TEXT("kind"),104);Cell->SetNumberField(TEXT("level"),30);}
            Cells.Add(MakeShared<FJsonValueObject>(Cell));
        }
        WorldMap->SetArrayField(TEXT("cells"),Cells);WorldMap->SetArrayField(TEXT("ownedCells"),Owned);WorldMap->SetArrayField(TEXT("bookmarks"),Bookmarks);
    }
    void PrepareEconomyLayoutFixture(bool bLongText)
    {
        Snapshot=BYMUI::Parse(TEXT("{\"selfId\":\"fixture\",\"home\":{},\"yard\":{},\"catalog\":{\"buildings\":[{\"id\":28,\"name\":\"American Flag\",\"description\":\"Decorate your yard with an original flag.\",\"texture\":\"buildingthumbs/28.png\"}]}}"));
        const auto H=BYMUI::Object(Snapshot,TEXT("home"));H->SetStringField(TEXT("id"),TEXT("fixture"));
        H->SetObjectField(TEXT("workers"),BYMUI::Parse(TEXT("{\"total\":2,\"busy\":1,\"available\":1,\"max\":5,\"entries\":[{\"id\":\"w1\",\"state\":\"working\",\"kind\":\"construction\",\"remaining\":120},{\"id\":\"w2\",\"state\":\"idle\"}]}")));
        const auto ShopData=BYMUI::Parse(TEXT("{\"shiny\":1500,\"storeAvailable\":true,\"canClearMushrooms\":true,\"products\":[{\"code\":\"BEW\",\"name\":\"1 Extra Worker\",\"description\":\"One extra worker to help you build and upgrade your village.\",\"price\":250,\"owned\":0,\"max\":4,\"canBuy\":true},{\"code\":\"ENL\",\"name\":\"More Yardage\",\"description\":\"Increase the size of your yard by 10% to make room for more stuff.\",\"price\":50,\"owned\":0,\"max\":6,\"canBuy\":true},{\"code\":\"BIP\",\"name\":\"Improved packing skills\",\"description\":\"Improves the capacity of all resources by 10%.\",\"price\":50,\"owned\":0,\"max\":10,\"canBuy\":true}],\"decorations\":[{\"type\":28,\"name\":\"American Flag\",\"price\":25,\"texture\":\"buildingthumbs/28.png\",\"owned\":0,\"limit\":0,\"canBuy\":true}]}"));
        if(bLongText)
        {
            const FString LongName=TEXT("A long localized original store product name that must remain readable within the selected purchase panel");
            const FString Token=FString::ChrN(160,TEXT('W'));
            const auto First=BYMUI::Array(ShopData,TEXT("products"))[0]->AsObject();
            First->SetStringField(TEXT("name"),LongName);
            First->SetStringField(TEXT("description"),Token+TEXT("\nAn extended product description wraps inside the scrolling list without moving the purchase actions outside the frame."));
            ShopData->SetBoolField(TEXT("storeAvailable"),false);ShopData->SetStringField(TEXT("storeReason"),Token+TEXT("\nComplete and repair your General Store before purchasing this item."));
        }
        H->SetObjectField(TEXT("shop"),ShopData);Snapshot->SetObjectField(TEXT("yard"),H);
        const auto SpeedData=BYMUI::Parse(TEXT("{\"speedups\":[{\"building\":\"b1\",\"job\":\"job1\",\"name\":\"General Store construction\",\"remaining\":180,\"revision\":1,\"options\":[{\"code\":\"SP1\",\"name\":\"Close enough\",\"price\":0,\"canBuy\":true},{\"code\":\"SP2\",\"name\":\"Reduce by 1 hour\",\"price\":20,\"canBuy\":false,\"reason\":\"Less than one hour of work remains.\"},{\"code\":\"SP3\",\"name\":\"Reduce by 2 hours\",\"price\":40,\"canBuy\":false,\"reason\":\"Less than two hours of work remains.\"},{\"code\":\"SP4\",\"name\":\"FINISH NOW!\",\"price\":1,\"canBuy\":false,\"reason\":\"Use the free speed-up for the final five minutes.\"}]}]}"));
        ShopData->SetArrayField(TEXT("speedups"),BYMUI::Array(SpeedData,TEXT("speedups")));
        H->SetObjectField(TEXT("economy"),BYMUI::Parse(TEXT("{\"mushrooms\":[{\"id\":\"m1\",\"x\":12,\"y\":16,\"frame\":0,\"picking\":false,\"canClear\":true}]}")));
        SelectedBuilding=TEXT("m1");
    }
    void PrepareMonsterManagementLayoutFixture(bool bLongText,bool bDamaged,bool bEmpty)
    {
        using namespace BYMUI;PrepareEconomyLayoutFixture(false);
        const auto HomeData=Home();HomeData->SetNumberField(TEXT("housingUsed"),620);HomeData->SetNumberField(TEXT("housingCapacity"),1000);
        HomeData->SetNumberField(TEXT("storageCapacity"),100000);HomeData->SetObjectField(TEXT("resources"),Parse(TEXT("{\"twigs\":5000,\"pebbles\":5000,\"putty\":5000,\"goo\":99000}")));
        TArray<TSharedPtr<FJsonValue>> Monsters,JuicerOptions,Waiting,Hatcheries;
        const auto MonsterOptions=MakeShared<FJsonObject>(),TrainOptions=MakeShared<FJsonObject>(),Army=MakeShared<FJsonObject>();
        for(int32 Index=1;Index<=15;++Index)
        {
            const FString Type=TEXT("C")+FString::FromInt(Index);
            const auto Monster=MakeShared<FJsonObject>();Monster->SetStringField(TEXT("id"),Type);
            Monster->SetStringField(TEXT("name"),Index==15?TEXT("Zafreeti"):bLongText&&Index==1?FString::ChrN(140,TEXT('W')):TEXT("Monster ")+Count(Index));
            Monster->SetStringField(TEXT("mediumTexture"),TEXT("monsters/")+Type+TEXT("-medium.jpg"));
            Monster->SetStringField(TEXT("portraitTexture"),TEXT("monsters/")+Type+TEXT("-portrait.jpg"));
            Monster->SetNumberField(TEXT("sourcePage"),1);Monster->SetNumberField(TEXT("sourceOrder"),Index);Monsters.Add(MakeShared<FJsonValueObject>(Monster));
            const auto Stats=Parse(TEXT("{\"hp\":200,\"damage\":60,\"speed\":1.2,\"goo\":250,\"housing\":10,\"time\":15}"));
            if(Index==15)Stats->SetNumberField(TEXT("damage"),-400);
            const auto Option=MakeShared<FJsonObject>();Option->SetBoolField(TEXT("unlocked"),true);Option->SetNumberField(TEXT("level"),1);
            Option->SetObjectField(TEXT("currentStats"),Stats);Option->SetObjectField(TEXT("nextStats"),Stats);MonsterOptions->SetObjectField(Type,Option);
            const auto Training=MakeShared<FJsonObject>();Training->SetBoolField(TEXT("canTrain"),!bDamaged&&!bLongText);Training->SetNumberField(TEXT("maxTrainCount"),20);Training->SetNumberField(TEXT("goo"),250);
            Training->SetStringField(TEXT("reason"),bDamaged?TEXT("Repair your Hatchery Control Center before adding monsters."):FString());TrainOptions->SetObjectField(Type,Training);
            const auto Juice=MakeShared<FJsonObject>();Juice->SetStringField(TEXT("type"),Type);Juice->SetNumberField(TEXT("ready"),bEmpty?0:4+Index);
            Juice->SetNumberField(TEXT("maxJuiceCount"),bEmpty?0:4+Index);Juice->SetBoolField(TEXT("canJuice"),!bEmpty&&!bDamaged&&!bLongText);
            Juice->SetNumberField(TEXT("housing"),10);Juice->SetNumberField(TEXT("sourceGoo"),250);Juice->SetNumberField(TEXT("gooPerMonster"),200);JuicerOptions.Add(MakeShared<FJsonValueObject>(Juice));
            Army->SetNumberField(Type,bEmpty?0:4+Index);
        }
        Object(Snapshot,TEXT("catalog"))->SetArrayField(TEXT("monsters"),Monsters);Snapshot->SetObjectField(TEXT("monsterOptions"),MonsterOptions);HomeData->SetObjectField(TEXT("army"),Army);
        for(int32 Index=0;Index<7;++Index)
        {
            const auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("id"),TEXT("queue-")+Count(Index));Entry->SetStringField(TEXT("type"),TEXT("C")+Count(Index+1));
            Entry->SetNumberField(TEXT("count"),20);Entry->SetNumberField(TEXT("refundGoo"),250);Entry->SetBoolField(TEXT("canCancel"),true);Waiting.Add(MakeShared<FJsonValueObject>(Entry));
        }
        for(int32 Index=1;Index<=5;++Index)
        {
            const FString BuildingId=TEXT("hatchery-")+Count(Index);const auto Hatch=MakeShared<FJsonObject>();Hatch->SetStringField(TEXT("building"),BuildingId);Hatch->SetNumberField(TEXT("level"),2);
            Hatch->SetStringField(TEXT("state"),bDamaged?TEXT("damaged"):TEXT("hatching"));Hatch->SetStringField(TEXT("pauseReason"),bDamaged?TEXT("Repair this Hatchery to resume hatching."):FString());
            Hatch->SetObjectField(TEXT("trainOptions"),TrainOptions);
            const auto Active=MakeShared<FJsonObject>();Active->SetStringField(TEXT("id"),TEXT("active-")+Count(Index));Active->SetStringField(TEXT("type"),TEXT("C")+Count(Index));
            Active->SetNumberField(TEXT("count"),1);Active->SetNumberField(TEXT("remaining"),15);Active->SetNumberField(TEXT("readyAt"),bDamaged?0:115);Active->SetNumberField(TEXT("refundGoo"),250);
            Hatch->SetObjectField(TEXT("active"),Active);Hatcheries.Add(MakeShared<FJsonValueObject>(Hatch));
        }
        const auto HCCState=MakeShared<FJsonObject>();HCCState->SetStringField(TEXT("building"),TEXT("hcc-fixture"));HCCState->SetBoolField(TEXT("present"),true);
        HCCState->SetBoolField(TEXT("canManage"),!bDamaged&&!bLongText);HCCState->SetBoolField(TEXT("canQueue"),!bDamaged);HCCState->SetNumberField(TEXT("queueCapacity"),7);
        HCCState->SetNumberField(TEXT("groupCapacity"),20);HCCState->SetNumberField(TEXT("queuedCount"),140);HCCState->SetArrayField(TEXT("queue"),Waiting);HCCState->SetObjectField(TEXT("trainOptions"),TrainOptions);
        HCCState->SetStringField(TEXT("reason"),bLongText?FString::ChrN(180,TEXT('W'))+TEXT("\nRepair the Hatchery Control Center before adding monsters."):bDamaged?TEXT("Repair your Hatchery Control Center to resume production."):FString());
        HCCState->SetNumberField(TEXT("finishCost"),15);HCCState->SetNumberField(TEXT("finishCount"),38);HCCState->SetNumberField(TEXT("finishHousing"),380);
        HCCState->SetStringField(TEXT("finishToken"),TEXT("fixture-finish"));HCCState->SetBoolField(TEXT("canFinish"),!bDamaged);HomeData->SetObjectField(TEXT("hcc"),HCCState);
        const auto JuicerState=MakeShared<FJsonObject>();JuicerState->SetStringField(TEXT("building"),TEXT("juicer-fixture"));JuicerState->SetNumberField(TEXT("level"),2);
        JuicerState->SetNumberField(TEXT("percent"),80);JuicerState->SetBoolField(TEXT("canManage"),!bDamaged);JuicerState->SetArrayField(TEXT("options"),JuicerOptions);
        JuicerState->SetNumberField(TEXT("pendingCount"),3);JuicerState->SetNumberField(TEXT("pendingGoo"),600);
        JuicerState->SetStringField(TEXT("reason"),bLongText?FString::ChrN(180,TEXT('W'))+TEXT("\nRepair the Monster Juicer before selecting more monsters."):bDamaged?TEXT("Repair the Monster Juicer above half health."):FString());
        if(bLongText)JuicerState->SetBoolField(TEXT("canManage"),false);
        HomeData->SetObjectField(TEXT("juicer"),JuicerState);HomeData->SetArrayField(TEXT("hatcheries"),Hatcheries);
        HomeData->SetArrayField(TEXT("buildings"),Array(Parse(TEXT("{\"buildings\":[{\"id\":\"hcc-fixture\",\"type\":16,\"level\":1},{\"id\":\"juicer-fixture\",\"type\":9,\"level\":2}]}")),TEXT("buildings")));
        Snapshot->SetObjectField(TEXT("yard"),HomeData);SampleTime=100;SampleClock=FPlatformTime::Seconds();ArmyTab=0;InspectedMonster=TEXT("C15");
        ConfirmedHCCBuilding=TEXT("hcc-fixture");ConfirmedHCCToken=TEXT("fixture-finish");ConfirmedHCCCost=15;
        JuiceBuilding=TEXT("juicer-fixture");JuiceType=TEXT("C1");JuiceCount=5;JuiceExpectedReady=5;JuiceExpectedLevel=2;JuiceGooPerMonster=200;
    }

    FString PrepareMissionLayoutFixture(FName Variant)
    {
        using namespace BYMUI;
        Snapshot=Parse(TEXT("{\"selfId\":\"mission-fixture\",\"now\":100,\"home\":{\"id\":\"mission-fixture\",\"resources\":{},\"missions\":{\"available\":true,\"readyCount\":5}},\"yard\":{\"id\":\"mission-fixture\"},\"catalog\":{\"monsters\":[{\"id\":\"C9\",\"name\":\"D.A.V.E.\",\"menuTexture\":\"creaturebuttons/C9.jpg\"}]}}"));
        TArray<TSharedPtr<FJsonValue>> Entries;
        for(int32 Index=0;Index<18;++Index)
        {
            const TSharedRef<FJsonObject> Entry=MakeShared<FJsonObject>();const FString Id=FString::Printf(TEXT("fixture_%d"),Index);
            Entry->SetStringField(TEXT("id"),Id);Entry->SetBoolField(TEXT("visible"),true);Entry->SetNumberField(TEXT("state"),Index<5?1:0);
            Entry->SetNumberField(TEXT("order"),Index);Entry->SetNumberField(TEXT("priority"),Variant==TEXT("MissionsPinned")&&Index==17?1:0);
            Entry->SetBoolField(TEXT("canClaim"),Index<5);Entry->SetStringField(TEXT("token"),TEXT("fixture-current"));
            Entry->SetStringField(TEXT("name"),Index==0?TEXT("Town Hall Level 4"):TEXT("Original quest layout fixture ")+FString::FromInt(Index));
            Entry->SetStringField(TEXT("description"),TEXT("Upgrade your Town Hall to Level 4."));Entry->SetStringField(TEXT("hint"),TEXT("Make space in your yard and finish the previous upgrade."));
            Entry->SetStringField(TEXT("iconTexture"),TEXT("missionicon/cat_construction.png"));Entry->SetStringField(TEXT("imageTexture"),TEXT("popups/nextlevel.v2.png"));
            Entry->SetObjectField(TEXT("rewards"),Parse(TEXT("{\"twigs\":1000000,\"pebbles\":1000000,\"putty\":0,\"goo\":2000,\"shiny\":0}")));
            Entry->SetNumberField(TEXT("xp"),6000);Entry->SetStringField(TEXT("reason"),Index<5?TEXT(""):TEXT("Complete the quest objective before collecting."));
            if(Index==0&&(Variant==TEXT("MissionPartial")||Variant==TEXT("MissionNoHousing")||Variant==TEXT("MissionStalePartial")))
            {
                Entry->SetStringField(TEXT("monsterType"),TEXT("C9"));Entry->SetNumberField(TEXT("nominalMonsters"),20);
                Entry->SetNumberField(TEXT("acceptedMonsters"),Variant==TEXT("MissionNoHousing")?0:3);Entry->SetNumberField(TEXT("lostMonsters"),Variant==TEXT("MissionNoHousing")?20:17);
                Entry->SetBoolField(TEXT("requiresPartial"),true);
            }
            if(Index==0&&Variant==TEXT("MissionLongInfo"))
            {
                Entry->SetStringField(TEXT("name"),FString::ChrN(160,TEXT('W')));Entry->SetNumberField(TEXT("state"),0);Entry->SetBoolField(TEXT("canClaim"),false);
                Entry->SetStringField(TEXT("description"),FString::ChrN(800,TEXT('W'))+TEXT("\nAn extended mission description with wrapping and original artwork."));
                Entry->SetStringField(TEXT("hint"),FString::ChrN(400,TEXT('W')));
                Entry->SetStringField(TEXT("reason"),FString::ChrN(180,TEXT('W')));
            }
            Entries.Add(MakeShared<FJsonValueObject>(Entry));
        }
        Missions()->SetArrayField(TEXT("entries"),Entries);
        return Json(Snapshot.ToSharedRef());
    }
    BYMUIAutomation::FFixture MakeMissionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& MissionId,const FVector2D& InitialViewport)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=BYMUI::Parse(EnrichedSnapshot);ViewportWidth=static_cast<float>(InitialViewport.X);ViewportHeight=static_cast<float>(InitialViewport.Y);
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;
        bCompactMissionDock=ViewportHeight<660.f;SampleTime=BYMUI::Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        SelectedMission=MissionId;Popup.Empty();MissionWindowState=Variant==TEXT("Minimized")?0:Variant==TEXT("Maximized")?2:1;
        if(SelectedMission.IsEmpty())for(const auto& Entry:MissionEntries()){SelectedMission=BYMUI::String(Entry,TEXT("id"));break;}
        if(Variant==TEXT("HUD")||Variant==TEXT("HUDMap"))
        {
            bGame=true;BuildGame();if(Variant==TEXT("HUDMap"))Popup=TEXT("MapRoom");
        }
        else
        {
            TSharedRef<SWidget> Content=SNullWidget::NullWidget;
            if(Variant==TEXT("Info")){Popup=TEXT("MissionInfo");Content=MissionInfoDialog();}
            else if(Variant==TEXT("Partial")||Variant==TEXT("StalePartial"))
            {
                MissionClaimQuote=Mission(SelectedMission);ConfirmedMissionToken=BYMUI::String(MissionClaimQuote,TEXT("token"));
                if(Variant==TEXT("StalePartial"))ConfirmedMissionToken+=TEXT("-old");
                Popup=TEXT("MissionClaim");Content=MissionClaimDialog();
            }
            else Content=MissionPanel(Variant==TEXT("List"));
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        }
        bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        Result.ObservedAction=StoreFixtureAction;const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            using namespace BYMUI;const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("visible"),View->MissionUIVisible());
                State->SetBoolField(TEXT("current"),View->MissionClaimQuoteCurrent());State->SetStringField(TEXT("yard"),String(View->Missions(),TEXT("yardId")));
                State->SetStringField(TEXT("resource"),View->MissionResourceName(View->SelectedMission,0));
                State->SetStringField(TEXT("texture"),View->MissionRewardTexture(View->SelectedMission,0));
                State->SetStringField(TEXT("border"),View->MissionSkinTexture(1919,1921));
                State->SetStringField(TEXT("weaponReward"),View->MissionWeaponRewardText(View->SelectedMission));
                State->SetStringField(TEXT("weaponProgress"),View->MissionWeaponProgressText(View->SelectedMission));
                State->SetStringField(TEXT("selectedWeapon"),View->SelectedChaosWeapon);State->SetBoolField(TEXT("research"),View->ChaosResearchTab);
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin()){if(View->Popup==TEXT("MissionClaim"))View->ConfirmMissionClaim();else View->CollectMission();}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("MissionInfo"));};
        Result.InvokeTextAction=[Weak](const FString& Action){if(const auto View=Weak.Pin()){if(Action==TEXT("lab")||Action==TEXT("factory"))View->OpenMissionWeaponBuilding(View->SelectedMission,Action==TEXT("lab"));}};
        Result.UpdateSnapshot=[Weak](const FString& Value){if(const auto View=Weak.Pin()){View->Snapshot=BYMUI::Parse(Value);View->bStoreFixtureBusy=false;}};
        return Result;
    }

    BYMUIAutomation::FFixture MakeRivalsFixture(ABYMPlayerController* Controller,const FString& LadderJson,bool bBeginnerOnly)
    {
        using namespace BYMUI;
        PC=Controller;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Controller?Controller->GetSnapshotObject():nullptr;SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        bGame=true;Popup=TEXT("Rivals");bBeginnerRivals=bBeginnerOnly;ReceiveRivalsPage(LadderJson);
        SeenSnapshot=Controller?Controller->SnapshotRevision:0;SeenLadder=Controller?Controller->LadderRevision:0;
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];
        RefreshPopup();SeenStructure=StructuralKey();bRefreshPopup=false;bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("beginnerOnly"),View->bBeginnerRivals);
                State->SetBoolField(TEXT("matches"),View->RivalPageMatches());State->SetNumberField(TEXT("page"),View->LadderPage);
                State->SetStringField(TEXT("emptyText"),View->RivalsEmptyText());
                State->SetArrayField(TEXT("entries"),View->RivalPageMatches()?Array(View->Ladder,TEXT("entries")):TArray<TSharedPtr<FJsonValue>>());
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin())View->SelectRivalsFilter(true);};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->SelectRivalsFilter(false);};
        Result.InvokePageAction=[Weak](int32 Page){if(const auto View=Weak.Pin())View->RequestRivalsPage(Page);};
        Result.InvokeScoutAction=[Weak](const FString& Id){if(const auto View=Weak.Pin())View->ScoutRankedYard(Id);};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {if(const auto View=Weak.Pin()){View->ReceiveRivalsPage(JsonText);if(View->PC.IsValid())View->SeenLadder=View->PC->LadderRevision;}};
        return Result;
    }

    BYMUIAutomation::FFixture MakeCatapultFixture(ABYMPlayerController* Controller,FName Variant,const FString& Item)
    {
        using namespace BYMUI;
        PC=Controller;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Controller?Controller->GetSnapshotObject():nullptr;SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        bGame=true;bWasAttacking=IsAttacking();InspectedCatapultItem=Item;Popup=TEXT("Catapult");
        SeenSnapshot=Controller?Controller->SnapshotRevision:0;SeenCommand=Controller?Controller->CommandRevision:0;
        if(Variant==TEXT("Building"))
        {
            for(const auto& Value:Array(Yard(),TEXT("buildings")))
                if(Number(Value->AsObject(),TEXT("type"))==51){SelectedBuilding=String(Value->AsObject(),TEXT("id"));if(Controller)Controller->SelectedBuilding=SelectedBuilding;break;}
            Popup=TEXT("Building");
        }
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];
        if(Variant==TEXT("Entry"))
        {Popup.Empty();PopupHost->SetContent(SNew(SBox).WidthOverride(190).HeightOverride(60).HAlign(HAlign_Center).VAlign(VAlign_Center)[CatapultEntry()]);}
        else RefreshPopup();
        SeenStructure=StructuralKey();bRefreshPopup=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetNumberField(TEXT("offerCount"),Array(View->Catapult(),TEXT("offers")).Num());
                State->SetBoolField(TEXT("canArm"),View->CanArmCatapult(View->InspectedCatapultItem));
                State->SetStringField(TEXT("description"),View->CatapultOfferText(View->InspectedCatapultItem));
                if(View->PC.IsValid())
                {State->SetStringField(TEXT("placement"),View->PC->PlacementMode);State->SetBoolField(TEXT("targeting"),View->PC->IsCatapultTargeting());State->SetBoolField(TEXT("selected"),View->PC->HasCatapultSelection());}
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,Variant,Item]()
        {if(const auto View=Weak.Pin()){if(Variant==TEXT("Entry"))View->CatapultEntryAction();else View->ChooseCatapultAmmo(Item);}};
        Result.InvokeCancelAction=[Weak]()
        {if(const auto View=Weak.Pin()){if(View->PC.IsValid())View->PC->CancelPlacement();View->ClosePopup();}};
        Result.InvokeTargetAction=[Weak](const FVector2D& Point)
        {if(const auto View=Weak.Pin();View&&View->PC.IsValid())View->PC->HandleCatapultTargetClick(Point);};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {
            if(const auto View=Weak.Pin();View&&View->PC.IsValid())
            {
                View->PC->ApplySnapshotForAutomation(JsonText);View->Snapshot=View->PC->GetSnapshotObject();
                View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();View->SeenSnapshot=View->PC->SnapshotRevision;
            }
        };
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakeChaosFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Type)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;SelectedChaosWeapon=Type;
        const FString Action=Variant.ToString();ChaosResearchTab=Variant==TEXT("Lab")||Action.StartsWith(TEXT("chaosResearch"));
        ShowChaos(ChaosResearchTab);if(Action.StartsWith(TEXT("chaos")))PrepareChaosAction(Action);
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {State->SetStringField(TEXT("popup"),View->Popup);State->SetStringField(TEXT("selected"),View->SelectedChaosWeapon);State->SetBoolField(TEXT("quoteCurrent"),View->ChaosQuoteCurrent());State->SetBoolField(TEXT("research"),View->ChaosResearchTab);State->SetStringField(TEXT("clock"),View->ChaosClock());}
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin())View->ConfirmChaosAction();};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowChaos(View->ChaosResearchTab);};
        Result.InvokePageAction=[Weak](int32 Page){if(const auto View=Weak.Pin())View->ShowChaos(Page==0);};
        Result.InvokeTextAction=[Weak](const FString& TypeId){if(const auto View=Weak.Pin();View&&View->ChaosWeapon(TypeId)){View->SelectedChaosWeapon=TypeId;View->bRefreshPopup=true;}};
        Result.UpdateSnapshot=[Weak](const FString& JsonText){if(const auto View=Weak.Pin()){View->Snapshot=Parse(JsonText);View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();}};
        bCaptureLayoutProbes=false;return Result;
    }
    BYMUIAutomation::FFixture MakeCarnageFixture(const FString& EnrichedSnapshot,FName Variant,int32 Stage)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;SelectedCarnageStage=Stage;Popup=TEXT("Events");
        if(Variant==TEXT("Attack"))PrepareCarnageAttack(Stage);
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
            [Variant==TEXT("Attack")?CarnageAttackDialog():Variant==TEXT("Menu")?MenuDialog():CarnageDialog()]]];
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetStringField(TEXT("calendar"),View->CarnageCalendarText());
                State->SetStringField(TEXT("schedule"),View->CarnageScheduleText());State->SetStringField(TEXT("progress"),View->CarnageProgressText());
                State->SetBoolField(TEXT("current"),View->CarnageAttackCurrent());State->SetNumberField(TEXT("stage"),View->SelectedCarnageStage);
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,Variant](){if(const auto View=Weak.Pin()){if(Variant==TEXT("Attack"))View->ConfirmCarnageAttack();else View->PrepareCarnageAttack(View->SelectedCarnageStage);}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin()){View->CarnageAttackQuote.Reset();View->ShowPopup(TEXT("Events"));}};
        Result.InvokeScoutAction=[Weak](const FString& StageText){if(const auto View=Weak.Pin())View->ScoutCarnage(FCString::Atoi(*StageText));};
        Result.InvokePageAction=[Weak](int32 NewStage){if(const auto View=Weak.Pin())View->SelectedCarnageStage=FMath::Clamp(NewStage,1,10);};
        Result.UpdateSnapshot=[Weak](const FString& Value){if(const auto View=Weak.Pin()){View->Snapshot=Parse(Value);View->SampleClock=FPlatformTime::Seconds();View->bStoreFixtureBusy=false;}};
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakeInfernoFixture(const FString& EnrichedSnapshot,FName Variant,int32 Stage)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;SelectedInfernoStage=Stage;
        Popup=Variant==TEXT("Emerge")?TEXT("InfernoEmerge"):Variant==TEXT("Attack")?TEXT("InfernoAttack"):TEXT("Inferno");
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.InvokePrimaryAction=[Weak,Variant](){if(const auto View=Weak.Pin())View->InfernoCommand(Variant==TEXT("Emerge")?TEXT("infernoEmerge"):TEXT("infernoInvade"),Variant==TEXT("Emerge")?0:View->SelectedInfernoStage);};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("Inferno"));};
        Result.UpdateSnapshot=[Weak](const FString& JsonText){if(const auto View=Weak.Pin())View->Snapshot=Parse(JsonText);};
        bCaptureLayoutProbes=false;return Result;
    }
    BYMUIAutomation::FFixture MakeInfernoMapFixture(const FString& EnrichedSnapshot,const FString& Response,FName Variant,const FString& Target)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        InfernoMapData=Object(Parse(Response),TEXT("infernoMap"));SelectedInfernoTarget=Target;
        bInfernoMapList=Variant==TEXT("List")||Variant==TEXT("LastPage");InfernoMapPage=Variant==TEXT("LastPage")?999:0;
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;Popup=TEXT("InfernoMap");
        if(Variant==TEXT("Attack"))PrepareInfernoMapAttack(Target);
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak](){const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {State->SetBoolField(TEXT("quoteCurrent"),View->InfernoMapAttackCurrent());State->SetNumberField(TEXT("page"),View->InfernoMapPage);State->SetStringField(TEXT("target"),View->SelectedInfernoTarget);}return Json(State);};
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin())View->ConfirmInfernoMapAttack();};
        Result.InvokeScoutAction=[Weak](const FString& Id){if(const auto View=Weak.Pin())View->ScoutInfernoMap(Id);};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("InfernoMap"));};
        Result.InvokeTextAction=[Weak](const FString& MapJson){if(const auto View=Weak.Pin())View->InfernoMapData=Object(Parse(MapJson),TEXT("infernoMap"));};
        Result.UpdateSnapshot=[Weak](const FString& JsonText){if(const auto View=Weak.Pin())View->Snapshot=Parse(JsonText);};
        bCaptureLayoutProbes=false;return Result;
    }
    BYMUIAutomation::FFixture MakeChampionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Id)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;SelectedChampion=Id;
        if(SelectedChampion.IsEmpty())SelectedChampion=String(Object(Champions(),TEXT("active")),TEXT("id"));
        ShowChampions(Variant==TEXT("Chamber")?2:Variant==TEXT("Choices")?3:Variant==TEXT("Evolution")?1:0);
        const FString Action=Variant.ToString();
        if(Action==TEXT("raise")||Action==TEXT("feed")||Action==TEXT("feedShiny")||Action==TEXT("evolve")||Action==TEXT("heal")
            ||Action==TEXT("rename")||Action==TEXT("freeze")||Action==TEXT("thaw")||Action==TEXT("release"))PrepareChampionAction(Action,Action==TEXT("raise")?Id:SelectedChampion);
        if(Variant==TEXT("Pending"))bStoreFixtureBusy=true;
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetStringField(TEXT("selected"),View->SelectedChampion);
                State->SetNumberField(TEXT("page"),View->ChampionPage);State->SetBoolField(TEXT("quoteCurrent"),View->ChampionQuoteCurrent());
                State->SetBoolField(TEXT("busy"),!View->Idle());State->SetStringField(TEXT("draft"),View->ChampionRenameDraft);
                State->SetBoolField(TEXT("renameValid"),View->ChampionRenameValid());State->SetStringField(TEXT("terms"),View->ChampionTerms());
                State->SetStringField(TEXT("clock"),View->ChampionClock(View->SelectedChampion));
                State->SetNumberField(TEXT("choiceCount"),Array(View->Champions(),TEXT("choices")).Num());
                State->SetNumberField(TEXT("frozenCount"),Array(View->Champions(),TEXT("frozen")).Num());
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin())View->ConfirmChampionAction();};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowChampions(View->ChampionReturnPage);};
        Result.InvokePageAction=[Weak](int32 Page){if(const auto View=Weak.Pin())View->ShowChampions(Page);};
        Result.InvokeTextAction=[Weak](const FString& Text){if(const auto View=Weak.Pin()){View->ChampionRenameDraft=Text;if(View->ChampionRenameInput)View->ChampionRenameInput->SetText(FText::FromString(Text));}};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {if(const auto View=Weak.Pin()){View->Snapshot=Parse(JsonText);View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();}};
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakeMonsterLabFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Type)
    {
        using namespace BYMUI;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(EnrichedSnapshot);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;SelectedLabPower=Type;Popup=TEXT("MonsterLab");
        if(Variant==TEXT("Start"))PrepareLabAction(TEXT("labStart"));
        else if(Variant==TEXT("Instant"))PrepareLabAction(TEXT("labInstant"));
        else if(Variant==TEXT("Cancel"))PrepareLabAction(TEXT("labCancel"));
        else if(Variant==TEXT("Finish"))PrepareLabAction(TEXT("labFinish"));
        else if(Variant==TEXT("Navigation")){ArmyTab=2;Popup=TEXT("Army");}
        else if(Variant==TEXT("Building")){SelectedBuilding=String(Lab(),TEXT("building"));Popup=TEXT("Building");}
        if(Variant==TEXT("Pending"))bStoreFixtureBusy=true;
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetStringField(TEXT("selected"),View->SelectedLabPower);
                State->SetBoolField(TEXT("quoteCurrent"),View->LabQuoteCurrent());State->SetBoolField(TEXT("busy"),!View->Idle());
                State->SetBoolField(TEXT("canOpen"),Bool(View->Lab(),TEXT("canOpen")));State->SetStringField(TEXT("clock"),View->LabClock());
                const auto Powers=Array(View->Lab(),TEXT("powers"));State->SetNumberField(TEXT("powerCount"),Powers.Num());
                State->SetStringField(TEXT("firstPower"),Powers.IsEmpty()?FString():String(Powers[0]->AsObject(),TEXT("type")));
                State->SetStringField(TEXT("lastPower"),Powers.IsEmpty()?FString():String(Powers.Last()->AsObject(),TEXT("type")));
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,Variant]()
        {if(const auto View=Weak.Pin()){if(Variant==TEXT("Navigation"))View->ShowLab();else if(Variant==TEXT("Details"))View->ShowLabBuilding();else View->ConfirmLabAction();}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowLab();};
        Result.UpdateSnapshot=[Weak](const FString& Json)
        {if(const auto View=Weak.Pin()){View->Snapshot=BYMUI::Parse(Json);View->SampleTime=BYMUI::Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();}};
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakeProtectionFixture(ABYMPlayerController* Controller)
    {
        using namespace BYMUI;PC=Controller;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Controller?Controller->GetSnapshotObject():nullptr;SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        Popup=TEXT("ProtectionConfirm");bGame=true;bWasAttacking=IsAttacking();
        SeenSnapshot=Controller?Controller->SnapshotRevision:0;SeenCommand=Controller?Controller->CommandRevision:0;
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        SeenStructure=StructuralKey();bRefreshPopup=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("current"),View->PC.IsValid()&&View->PC->ProtectionConfirmationCurrent());}return Json(State);};
        Result.InvokePrimaryAction=[Weak]()
        {if(const auto View=Weak.Pin();View&&View->PC.IsValid()&&View->PC->ConfirmProtectionAction())View->ClosePopup();};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ClosePopup();};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {if(const auto View=Weak.Pin();View&&View->PC.IsValid())
            {View->PC->ApplySnapshotForAutomation(JsonText);View->Snapshot=View->PC->GetSnapshotObject();View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();}};
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakeStoreExpansionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& ProductCode)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=BYMUI::Parse(EnrichedSnapshot);SampleTime=BYMUI::Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;
        const FString ProductKind=BYMUI::String(Product(ProductCode),TEXT("kind"));
        StoreCategory=Variant==TEXT("Protection")||ProductKind==TEXT("protection")||ProductKind==TEXT("combat")?3:
            Variant==TEXT("Construction")||ProductKind==TEXT("tools")?0:
            Variant==TEXT("Overdrive")||ProductCode.StartsWith(TEXT("HOD"))||ProductCode==TEXT("POD")||ProductCode==TEXT("FIX")?2:1;
        bStoreOverdrivePage=StoreCategory==2;
        SelectedProduct=ProductCode;Popup=TEXT("Store");
        if(Variant==TEXT("Speedup")){SpeedupBuilding=ProductCode;SpeedupCode=TEXT("SP4");StoreCategory=2;bStoreOverdrivePage=false;}
        if(Variant==TEXT("Locker")||Variant==TEXT("Academy")){ArmyTab=Variant==TEXT("Locker")?1:2;InspectedMonster=ProductCode;Popup=TEXT("Army");}
        if(Variant==TEXT("WorkBuilding")){SelectedBuilding=ProductCode;Popup=TEXT("Building");}
        if(Variant==TEXT("Confirm"))PrepareStorePurchase(ProductCode);
        if(Variant==TEXT("Hatchery")){ArmyTab=0;Popup=TEXT("Army");}
        if(Variant==TEXT("HCC"))Popup=TEXT("HatcheryControl");
        if(Variant==TEXT("Collector"))
        {
            for(const auto& Value:BYMUI::Array(Yard(),TEXT("buildings")))
                if(BYMUI::Number(Value->AsObject(),TEXT("type"))>=1&&BYMUI::Number(Value->AsObject(),TEXT("type"))<=4)
                {SelectedBuilding=BYMUI::String(Value->AsObject(),TEXT("id"));break;}
            Popup=TEXT("Building");
        }
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];RefreshPopup();
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=StoreFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();if(View)
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetStringField(TEXT("selected"),View->SelectedProduct);
                State->SetBoolField(TEXT("quoteCurrent"),View->StorePurchaseCurrent());State->SetBoolField(TEXT("busy"),!View->Idle());
                const auto Entries=View->StoreProductEntries();State->SetNumberField(TEXT("productCount"),Entries.Num());
                State->SetStringField(TEXT("firstProduct"),Entries.IsEmpty()?FString():BYMUI::String(Entries[0],TEXT("code")));
                State->SetStringField(TEXT("lastProduct"),Entries.IsEmpty()?FString():BYMUI::String(Entries.Last(),TEXT("code")));
                State->SetStringField(TEXT("clock"),View->HatcheryOverdriveStatus());
                State->SetStringField(TEXT("productionClock"),View->ProductionOverdriveStatus());
            }
            return BYMUI::Json(State);
        };
        const auto Work=SpeedupJob(SpeedupBuilding),WorkOption=SpeedupOption(SpeedupBuilding,SpeedupCode);
        const FString WorkBuilding=SpeedupBuilding,WorkId=BYMUI::String(Work,TEXT("job")),WorkKind=BYMUI::String(Work,TEXT("kind")),WorkCode=SpeedupCode;
        const int32 WorkRevision=static_cast<int32>(BYMUI::Number(Work,TEXT("revision")));const int64 WorkQuote=static_cast<int64>(BYMUI::Number(WorkOption,TEXT("price")));
        Result.InvokePrimaryAction=[Weak,Variant,ProductCode,WorkBuilding,WorkId,WorkKind,WorkCode,WorkRevision,WorkQuote]()
        {if(const auto View=Weak.Pin())
            {if(Variant==TEXT("Collector"))View->OpenStoreConsumable(ProductCode);
             else if(Variant==TEXT("StartRepairs"))View->StartAllRepairs();
             else if(Variant==TEXT("Speedup"))View->UseStoreSpeedup(WorkBuilding,WorkId,WorkKind,WorkCode,WorkRevision,WorkQuote);
             else if(Variant==TEXT("Locker")||Variant==TEXT("Academy"))View->OpenBuildingSpeedup(View->MonsterWorkSpeedupBuilding());
             else if(Variant==TEXT("WorkBuilding"))View->OpenBuildingSpeedup(ProductCode);
             else View->ConfirmStorePurchase();}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("Store"));};
        Result.UpdateSnapshot=[Weak](const FString& Json)
        {if(const auto View=Weak.Pin()){View->Snapshot=BYMUI::Parse(Json);View->SampleTime=BYMUI::Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();}};
        bCaptureLayoutProbes=false;return Result;
    }

    BYMUIAutomation::FFixture MakePlannerFixture(const FString& EnrichedSnapshot,FName Variant)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=BYMUI::Parse(EnrichedSnapshot);Popup=TEXT("YardPlanner");
        SampleTime=BYMUI::Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        BYMUIAutomation::FFixture Result;
        if(Variant==TEXT("Canvas"))
        {
            Result.ObservedAction=MakeShared<FString>();const TSharedPtr<FString> Observed=Result.ObservedAction;
            const TSharedRef<SBYMYardPlanner> Canvas=SAssignNew(PlannerCanvas,SBYMYardPlanner)
                .YardData_Lambda([this](){return Yard();}).PlannerData_Lambda([this](){return PlannerState();}).CanInteract(true)
                .BrushResolver([this](const FString& Path){return ImageBrush(Path);}).LabelFont(BYMUI::Font(10))
                .OnMove_Lambda([Observed](const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY)
                {
                    const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("building"),Id);Request->SetNumberField(TEXT("x"),X);Request->SetNumberField(TEXT("y"),Y);
                    Request->SetNumberField(TEXT("expectedX"),ExpectedX);Request->SetNumberField(TEXT("expectedY"),ExpectedY);*Observed=BYMUI::Json(Request);
                });
            ChildSlot[Canvas];RecordLayoutProbe(TEXT("PlannerCanvas"),Canvas);
        }
        else
        {
            if(Variant==TEXT("Store")){bPlannerStoreReturn=true;StoreCategory=0;SelectedProduct=TEXT("ENL");Popup=TEXT("Store");}
            const TSharedRef<SWidget> Content=Variant==TEXT("Store")?StoreDialog():PlannerDialog();
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        }
        const TWeakPtr<SBYMYardPlanner> Canvas=PlannerCanvas;
        Result.ReadState=[Canvas]()
        {
            const auto View=Canvas.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                State->SetBoolField(TEXT("selected"),View->HasSelection());State->SetBoolField(TEXT("valid"),View->IsPreviewValid());
                State->SetBoolField(TEXT("ranges"),View->ShowsRanges());State->SetNumberField(TEXT("zoom"),View->GetZoom());
                State->SetNumberField(TEXT("x"),View->GetPreviewPosition().X);State->SetNumberField(TEXT("y"),View->GetPreviewPosition().Y);
                State->SetStringField(TEXT("status"),View->GetStatusText());
            }
            return BYMUI::Json(State);
        };
        bCaptureLayoutProbes=false;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;return Result;
    }

    BYMUIAutomation::FFixture MakeConstructionFixture(const FString& EnrichedSnapshot,int32 Group,int32 Page)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=BYMUI::Parse(EnrichedSnapshot);BuildGroup=Group;BuildPage=Page;Popup=TEXT("Construction");
        SampleTime=BYMUI::Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        const TSharedRef<SWidget> Content=Construction();
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;return Result;
    }

    BYMUIAutomation::FFixture MakeRailgunFixture(ABYMPlayerController* Controller,bool bPlaced)
    {
        using namespace BYMUI;
        PC=Controller;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Controller?Controller->GetSnapshotObject():nullptr;Blueprint=118;BuildGroup=3;
        SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        bGame=true;SeenSnapshot=Controller?Controller->SnapshotRevision:0;SeenCommand=Controller?Controller->CommandRevision:0;
        if(bPlaced)for(const auto& Value:Array(Yard(),TEXT("buildings")))
            if(Number(Value->AsObject(),TEXT("type"))==118){SelectedBuilding=String(Value->AsObject(),TEXT("id"));if(Controller)Controller->SelectedBuilding=SelectedBuilding;break;}
        Popup=bPlaced?TEXT("Building"):TEXT("Blueprint");
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];
        RefreshPopup();SeenStructure=StructuralKey();bRefreshPopup=false;bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak,bPlaced]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                const auto Railgun=Object(bPlaced?View->Building(View->SelectedBuilding):View->BuildOption(118),TEXT("railgun"));
                State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("canBuild"),View->CanBeginBuildingPlacement(118));
                State->SetBoolField(TEXT("canUpgrade"),View->CanUpgradeBuilding(View->SelectedBuilding));
                State->SetStringField(TEXT("building"),View->SelectedBuilding);State->SetStringField(TEXT("rules"),View->RailgunRulesText(Railgun));
                State->SetStringField(TEXT("stats"),View->RailgunStatsText(Railgun));State->SetStringField(TEXT("next"),View->RailgunUpgradeText(View->SelectedBuilding));
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,bPlaced]()
            {if(const auto View=Weak.Pin()){if(bPlaced)View->BeginBuildingUpgrade(View->SelectedBuilding);else View->BeginBuildingPlacement(118);}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())if(View->PC.IsValid())View->PC->CancelPlacement();};
        Result.InvokeTargetAction=[Weak](const FVector2D& Point)
            {if(const auto View=Weak.Pin())if(View->PC.IsValid())View->PC->HandleBoardClick(FMath::FloorToInt(Point.X),FMath::FloorToInt(Point.Y));};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {
            if(const auto View=Weak.Pin())if(View->PC.IsValid())
            {
                View->PC->ApplySnapshotForAutomation(JsonText);View->Snapshot=View->PC->GetSnapshotObject();
                View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();View->SeenSnapshot=View->PC->SnapshotRevision;
            }
        };
        return Result;
    }

    BYMUIAutomation::FFixture MakeBuildingRecycleFixture(const FString& JsonText,const FString& Id,bool Confirm)
    {
        using namespace BYMUI;
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Parse(JsonText);SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        StoreFixtureAction=MakeShared<FString>();bStoreFixtureBusy=false;bGame=true;
        SelectedBuilding=Id;Popup=TEXT("Building");if(Confirm)BeginBuildingRecycling(Id);
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];
        RefreshPopup();bRefreshPopup=false;bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        Result.ObservedAction=StoreFixtureAction;const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto State=MakeShared<FJsonObject>();if(const auto View=Weak.Pin())
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("current"),View->BuildingRecycleQuoteCurrent());
                State->SetStringField(TEXT("refund"),View->BuildingRecycleRefundText());State->SetStringField(TEXT("loss"),View->BuildingRecycleLossText());
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,Confirm](){if(const auto View=Weak.Pin()){if(Confirm)View->ConfirmBuildingRecycling();else View->BeginBuildingRecycling(View->SelectedBuilding);}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("Building"));};
        Result.InvokeScoutAction=[Weak](const FString& BuildingId){if(const auto View=Weak.Pin())View->BeginBuildingRecycling(BuildingId);};
        Result.UpdateSnapshot=[Weak](const FString& Value){if(const auto View=Weak.Pin()){View->Snapshot=Parse(Value);View->bStoreFixtureBusy=false;}};
        return Result;
    }

    BYMUIAutomation::FFixture MakeTrapFixture(ABYMPlayerController* Controller,int32 Type,bool bPlaced,bool bRecycle)
    {
        using namespace BYMUI;
        PC=Controller;bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        Snapshot=Controller?Controller->GetSnapshotObject():nullptr;Blueprint=Type;BuildGroup=3;
        SampleTime=Number(Snapshot,TEXT("now"));SampleClock=FPlatformTime::Seconds();
        bGame=true;SeenSnapshot=Controller?Controller->SnapshotRevision:0;SeenCommand=Controller?Controller->CommandRevision:0;
        if(bPlaced)for(const auto& Value:Array(Yard(),TEXT("buildings")))
            if(Number(Value->AsObject(),TEXT("type"))==Type){SelectedBuilding=String(Value->AsObject(),TEXT("id"));if(Controller)Controller->SelectedBuilding=SelectedBuilding;break;}
        Popup=bPlaced?TEXT("Building"):TEXT("Blueprint");if(bRecycle)BeginTrapRecycling(SelectedBuilding);
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)[SAssignNew(PopupHost,SBox)]];
        RefreshPopup();SeenStructure=StructuralKey();bRefreshPopup=false;bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                State->SetStringField(TEXT("popup"),View->Popup);State->SetBoolField(TEXT("canBuild"),View->CanBeginBuildingPlacement(View->Blueprint));
                State->SetNumberField(TEXT("blueprint"),View->Blueprint);State->SetStringField(TEXT("status"),View->TrapStatusText(View->SelectedBuilding));
                State->SetStringField(TEXT("rules"),View->TrapRulesText(Object(View->BuildOption(View->Blueprint),TEXT("trap"))));
                State->SetBoolField(TEXT("recycleCurrent"),View->TrapRecycleQuoteCurrent());State->SetStringField(TEXT("refund"),View->TrapRecycleRefundText());
            }
            return Json(State);
        };
        Result.InvokePrimaryAction=[Weak,bRecycle](){if(const auto View=Weak.Pin()){if(bRecycle)View->ConfirmTrapRecycling();else View->BeginBuildingPlacement(View->Blueprint);}};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ShowPopup(TEXT("Building"));};
        Result.InvokeScoutAction=[Weak](const FString& Id){if(const auto View=Weak.Pin())View->BeginTrapRecycling(Id);};
        Result.InvokePageAction=[Weak](int32 SelectedType){if(const auto View=Weak.Pin())View->SelectBuildingBlueprint(SelectedType);};
        Result.InvokeTargetAction=[Weak](const FVector2D& Point)
            {if(const auto View=Weak.Pin())if(View->PC.IsValid())View->PC->HandleBoardClick(FMath::FloorToInt(Point.X),FMath::FloorToInt(Point.Y));};
        Result.UpdateSnapshot=[Weak](const FString& JsonText)
        {
            if(const auto View=Weak.Pin())if(View->PC.IsValid())
            {
                View->PC->ApplySnapshotForAutomation(JsonText);View->Snapshot=View->PC->GetSnapshotObject();
                View->SampleTime=Number(View->Snapshot,TEXT("now"));View->SampleClock=FPlatformTime::Seconds();View->SeenSnapshot=View->PC->SnapshotRevision;
            }
        };
        return Result;
    }

    BYMUIAutomation::FFixture MakeAdminFixture(const FString& JsonText,bool bEligible)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        AdminFixtureAction=MakeShared<FString>();bAdminFixtureEligible=bEligible;
        if(bEligible)ReceiveAdminSnapshot(JsonText);Popup=bEligible?TEXT("ServerAdmin"):TEXT("Menu");
        const TSharedRef<SWidget> Content=bEligible?AdminDialog():MenuDialog();
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24,34,24,130)
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=AdminFixtureAction;
        const TWeakPtr<SBYMRoot> Weak=StaticCastSharedRef<SBYMRoot>(AsShared());
        Result.ReadState=[Weak]()
        {
            const auto View=Weak.Pin();const auto State=MakeShared<FJsonObject>();
            if(View)
            {
                State->SetStringField(TEXT("counter"),View->AdminCounterText());State->SetStringField(TEXT("status"),View->AdminStatusText());
                State->SetStringField(TEXT("roster"),View->AdminRosterText());State->SetStringField(TEXT("result"),View->AdminCommandResult);
                State->SetStringField(TEXT("input"),View->AdminInput?View->AdminInput->GetText().ToString():FString());
                State->SetBoolField(TEXT("eligible"),View->AdminAvailable());State->SetBoolField(TEXT("paused"),View->bAdminFeedPaused);
                State->SetNumberField(TEXT("history"),View->AdminHistory.Num());State->SetNumberField(TEXT("filter"),View->AdminFilter);
            }
            return BYMUI::Json(State);
        };
        Result.UpdateSnapshot=[Weak](const FString& Json){if(const auto View=Weak.Pin())View->ReceiveAdminSnapshot(Json);};
        Result.InvokeScoutAction=[Weak](const FString& Command){if(const auto View=Weak.Pin())View->RunAdminCommand(Command);};
        Result.InvokePrimaryAction=[Weak](){if(const auto View=Weak.Pin())if(View->AdminInput)View->RunAdminCommand(View->AdminInput->GetText().ToString());};
        Result.InvokeCancelAction=[Weak](){if(const auto View=Weak.Pin())View->ToggleAdminFeedPause();};
        Result.InvokePageAction=[Weak](int32 Filter){if(const auto View=Weak.Pin())View->SetAdminFilter(Filter);};
        Result.InvokeTargetAction=[Weak](const FVector2D& Direction){if(const auto View=Weak.Pin())View->AdminRecallCommand(Direction.X<0?-1:1);};
        return Result;
    }

    BYMUIAutomation::FFixture MakeMenuFixture(bool bHost,bool bCommandPending,bool bSaveFailed)
    {
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        MenuFixtureAction=MakeShared<FString>();bMenuFixtureHost=bHost;bMenuFixtureBusy=bCommandPending;
        MenuExitError=bSaveFailed?FString(TEXT("Unable to save the hosted world. The game is still running. The destination could not be written; free space and retry.")):FString();
        Snapshot=BYMUI::Parse(TEXT("{\"selfId\":\"menu-owner\",\"yard\":{\"id\":\"menu-owner\"}}"));
        Snapshot->SetStringField(TEXT("runtimeVersion"),BYMBuildInfo::Version());
        Popup=TEXT("Menu");const TSharedRef<SWidget> Content=MenuDialog();
        // Use the same reserved HUD space as BuildGame's real popup host.
        ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24,34,24,130)
            [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;Result.ObservedAction=MenuFixtureAction;
        const TSharedRef<SBYMRoot> View=SharedThis(this);
        Result.InvokePrimaryAction=[View](){View->MenuSessionAction(true);};
        Result.InvokeCancelAction=[View](){View->MenuSessionAction(false);};
        return Result;
    }

    BYMUIAutomation::FFixture MakeLayoutFixture(FName Variant)
    {
        if(Variant==TEXT("MissionsDock")||Variant==TEXT("MissionsPinned")||Variant==TEXT("MissionsMinimized")||Variant==TEXT("MissionsMaximized")
            ||Variant==TEXT("MissionInfo")||Variant==TEXT("MissionLongInfo")||Variant==TEXT("MissionPartial")||Variant==TEXT("MissionNoHousing")||Variant==TEXT("MissionStalePartial"))
        {
            const FString Data=PrepareMissionLayoutFixture(Variant);
            const FName View=Variant==TEXT("MissionsMinimized")?FName(TEXT("Minimized")):Variant==TEXT("MissionsMaximized")?FName(TEXT("Maximized"))
                :Variant==TEXT("MissionInfo")||Variant==TEXT("MissionLongInfo")?FName(TEXT("Info")):Variant==TEXT("MissionStalePartial")?FName(TEXT("StalePartial"))
                :Variant==TEXT("MissionPartial")||Variant==TEXT("MissionNoHousing")?FName(TEXT("Partial")):FName(TEXT("Dock"));
            return MakeMissionFixture(Data,View,TEXT("fixture_0"),FVector2D(1280,720));
        }
        // Tests instantiate these production builders without a controller or
        // connection. Probes refer to the actual leaf/panel widgets, not copies.
        bCaptureLayoutProbes=true;LayoutProbes.Reset();BoardInputBlockers.Reset();
        TSharedPtr<FBYMUIArt> PreviousTitle;
        LayoutFixtureStatus=TEXT("Select a building, or choose a construction or deployment tool.");
        if(Variant==TEXT("LoginLongStatus"))
        {
            LayoutFixtureStatus=TEXT("Unable to connect to this host. Check its address and try again.\n")+FString::ChrN(180,TEXT('W'));
            for(int32 I=0;I<24;++I)LayoutFixtureStatus+=TEXT("\nThe host returned additional connection details. Your sign-in actions remain available below.");
        }
        if(Variant==TEXT("ColdAssets"))
        {
            PreviousTitle=Art.FindRef(TEXT("ui/title.png"));
            UTexture2D* ColdTexture=UTexture2D::CreateTransient(4,4);
            // Construct the real brush while its resource is 4x4. Retain the
            // previous brush until BuildLogin replaces the previous widget tree.
            Art.Add(TEXT("ui/title.png"),MakeShared<FBYMUIArt>(ColdTexture,SourceImageSize(TEXT("ui/title.png"))));
        }
        if(Variant==TEXT("HCC")||Variant==TEXT("HCCLongText")||Variant==TEXT("HCCDamaged")||Variant==TEXT("FinishHCC")
            ||Variant==TEXT("Juicer")||Variant==TEXT("JuicerLongText")||Variant==TEXT("JuicerEmpty")||Variant==TEXT("ConfirmJuice")||Variant==TEXT("BunkerJuice"))
        {
            PrepareMonsterManagementLayoutFixture(Variant==TEXT("HCCLongText")||Variant==TEXT("JuicerLongText"),Variant==TEXT("HCCDamaged"),Variant==TEXT("JuicerEmpty"));
            TSharedRef<SWidget> Content=SNullWidget::NullWidget;
            if(Variant==TEXT("FinishHCC")){Popup=TEXT("FinishHCC");Content=HCCFinishDialog();}
            else if(Variant==TEXT("ConfirmJuice")||Variant==TEXT("BunkerJuice"))
            {
                if(Variant==TEXT("BunkerJuice"))
                {
                    JuiceBunker=SelectedBunker=TEXT("bunker-fixture");JuiceCount=1;
                    Home()->SetArrayField(TEXT("bunkers"),BYMUI::Array(BYMUI::Parse(TEXT("{\"bunkers\":[{\"building\":\"bunker-fixture\",\"options\":[{\"type\":\"C1\",\"stored\":5,\"canJuice\":true,\"maxJuiceCount\":5,\"gooPerMonster\":200}]}]}")),TEXT("bunkers")));
                }
                Popup=TEXT("ConfirmJuice");Content=JuiceConfirmationDialog();
            }
            else if(Variant==TEXT("Juicer")||Variant==TEXT("JuicerLongText")||Variant==TEXT("JuicerEmpty")){Popup=TEXT("Juicer");Content=JuicerDialog();}
            else{Popup=TEXT("HatcheryControl");Content=HCCDialog();}
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        }
        else if(Variant==TEXT("MapRoom")||Variant==TEXT("MapRoomLongText")||Variant==TEXT("MapRoomLocked")||Variant==TEXT("MapRoomPaged")||Variant==TEXT("MapRoomGlobe")||Variant==TEXT("MapAttack"))
        {
            PrepareMapLayoutFixture(Variant==TEXT("MapRoomLongText"),Variant==TEXT("MapRoomLocked"));
            bPlanetDetails=Variant!=TEXT("MapRoomGlobe");
            if(Variant==TEXT("MapRoomPaged"))
            {MapOwnedPage=1;WorldMap->SetNumberField(TEXT("ownedPage"),1);WorldMap->SetNumberField(TEXT("ownedPages"),3);WorldMap->SetNumberField(TEXT("ownedTotal"),121);}
            Popup=TEXT("MapRoom");

            // Use the production full-viewport host, including the real modal layer.
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(24,34,24,130)[SAssignNew(PopupHost,SBox)]
                +SOverlay::Slot()[SAssignNew(PlanetHost,SBox)]];
            RefreshPopup();
            if(Variant==TEXT("MapAttack")){ConfirmMapAction(TEXT("MapAttack"));RefreshPopup();}
        }
        else if(Variant==TEXT("HUDWorkers"))
        {
            PrepareEconomyLayoutFixture(false);bGame=true;BuildGame();
        }
        else if(Variant==TEXT("Store")||Variant==TEXT("StoreLongText")||Variant==TEXT("StoreSpeedups")||Variant==TEXT("Workers")||Variant==TEXT("Mushroom")||Variant==TEXT("Decoration"))
        {
            PrepareEconomyLayoutFixture(Variant==TEXT("StoreLongText"));
            if(Variant==TEXT("StoreSpeedups"))StoreCategory=2;
            TSharedRef<SWidget> Content=SNullWidget::NullWidget;
            if(Variant==TEXT("Workers"))Content=WorkerHUD();
            else if(Variant==TEXT("Mushroom"))Content=MushroomDialog();
            else if(Variant==TEXT("Decoration"))Content=DecorationDialog(28);
            else Content=StoreDialog();
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(28)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Content]]];
        }
        else if(Variant==TEXT("HUD"))
        {
            Snapshot=BYMUI::Parse(TEXT("{\"selfId\":\"fixture\",\"home\":{\"id\":\"fixture\"},\"yard\":{\"id\":\"fixture\",\"name\":\"Fixture yard\"},\"battle\":{\"attacker\":\"fixture\",\"phase\":\"deploying\"}}"));
            bGame=true;BuildGame();
        }
        else if(Variant==TEXT("SharedDialog"))
        {
            const TSharedRef<SVerticalBox> Body=DialogBody(TEXT("Monster Bunker"));
            const TSharedRef<SWidget> Caption=Text(TEXT("Transfer monsters from Housing"),12,BYMUI::Ink,true);
            const TSharedRef<SWidget> Picture=Image(TEXT("ui/title.png"),360,111);
            const TSharedRef<SWidget> Paragraph=Text(TEXT("Choose monsters from Housing and transfer them into this Bunker. Transferred monsters defend your yard during an invasion. Removing a stored monster is permanent and gives no refund."),12,BYMUI::Muted,false,680);
            const TSharedRef<SScrollBox> Status=SNew(SScrollBox)+SScrollBox::Slot()[Paragraph];
            const TSharedRef<SHorizontalBox> Actions=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(TEXT("Go back"),[](){})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(TEXT("Transfer"),[](){})];
            Body->AddSlot().AutoHeight()[Caption];Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,10)[Picture];
            Body->AddSlot().FillHeight(1).Padding(0,8)[Status];Body->AddSlot().AutoHeight()[Actions];
            RecordLayoutProbe(TEXT("Caption"),Caption);RecordLayoutProbe(TEXT("Image"),Picture);
            RecordLayoutProbe(TEXT("Paragraph"),Paragraph);RecordLayoutProbe(TEXT("Status"),Status);RecordLayoutProbe(TEXT("Actions"),Actions);
            ChildSlot[SNew(SOverlay)+SOverlay::Slot().Padding(28)
                [SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Frame(Body,750,560)]]];
        }
        else BuildLogin(true);
        bCaptureLayoutProbes=false;
        BYMUIAutomation::FFixture Result;Result.OwnerLifetime=AsShared();Result.Root=AsShared();Result.Probes=LayoutProbes;return Result;
    }
#endif
};

#if WITH_DEV_AUTOMATION_TESTS
BYMUIAutomation::FFixture BYMUIAutomation::BuildMissionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& MissionId,const FVector2D& InitialViewport)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeMissionFixture(EnrichedSnapshot,Variant,MissionId,InitialViewport);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildRivalsFixture(ABYMPlayerController* Controller,const FString& LadderJson,bool bBeginnerOnly)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeRivalsFixture(Controller,LadderJson,bBeginnerOnly);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildCatapultFixture(ABYMPlayerController* Controller,FName Variant,const FString& Item)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeCatapultFixture(Controller,Variant,Item);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildProtectionFixture(ABYMPlayerController* Controller)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeProtectionFixture(Controller);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildChampionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Id)
{
    const auto Root=SNew(SBYMRoot);
    return Root->MakeChampionFixture(EnrichedSnapshot,Variant,Id);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildChaosFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Type)
{
    const auto Root=SNew(SBYMRoot).Controller(TWeakObjectPtr<ABYMPlayerController>());
    return Root->MakeChaosFixture(EnrichedSnapshot,Variant,Type);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildCarnageFixture(const FString& EnrichedSnapshot,FName Variant,int32 Stage)
{
    const auto Root=SNew(SBYMRoot).Controller(TWeakObjectPtr<ABYMPlayerController>());
    return Root->MakeCarnageFixture(EnrichedSnapshot,Variant,Stage);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildInfernoFixture(const FString& EnrichedSnapshot,FName Variant,int32 Stage)
{
    const auto Root=SNew(SBYMRoot).Controller(TWeakObjectPtr<ABYMPlayerController>());
    return Root->MakeInfernoFixture(EnrichedSnapshot,Variant,Stage);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildInfernoMapFixture(const FString& EnrichedSnapshot,const FString& MapResponse,FName Variant,const FString& Target)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot).Controller(TWeakObjectPtr<ABYMPlayerController>());
    return Root->MakeInfernoMapFixture(EnrichedSnapshot,MapResponse,Variant,Target);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildMonsterLabFixture(const FString& EnrichedSnapshot,FName Variant,const FString& Type)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeMonsterLabFixture(EnrichedSnapshot,Variant,Type);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildStoreExpansionFixture(const FString& EnrichedSnapshot,FName Variant,const FString& ProductCode)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeStoreExpansionFixture(EnrichedSnapshot,Variant,ProductCode);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildPlannerFixture(const FString& EnrichedSnapshot,FName Variant)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakePlannerFixture(EnrichedSnapshot,Variant);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildConstructionFixture(const FString& EnrichedSnapshot,int32 Group,int32 Page)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeConstructionFixture(EnrichedSnapshot,Group,Page);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildRailgunFixture(ABYMPlayerController* Controller,bool bPlaced)
{
    const auto Root=SNew(SBYMRoot);
    return Root->MakeRailgunFixture(Controller,bPlaced);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildBuildingRecycleFixture(const FString& EnrichedSnapshot,const FString& BuildingId,bool Confirm)
{
    TSharedRef<SBYMRoot> Root=SNew(SBYMRoot).Controller(nullptr);
    return Root->MakeBuildingRecycleFixture(EnrichedSnapshot,BuildingId,Confirm);
}

BYMUIAutomation::FFixture BYMUIAutomation::BuildTrapFixture(ABYMPlayerController* Controller,int32 Type,bool bPlaced,bool bRecycle)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeTrapFixture(Controller,Type,bPlaced,bRecycle);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildLayoutFixture(FName Variant)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeLayoutFixture(Variant);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildAdminFixture(const FString& HostSnapshot,bool bEligible)
{
    const auto Root=SNew(SBYMRoot);
    return Root->MakeAdminFixture(HostSnapshot,bEligible);
}
BYMUIAutomation::FFixture BYMUIAutomation::BuildMenuFixture(bool bHost,bool bCommandPending,bool bSaveFailed)
{
    const TSharedRef<SBYMRoot> Root=SNew(SBYMRoot);
    return Root->MakeMenuFixture(bHost,bCommandPending,bSaveFailed);
}
#endif

void ABYMHUD::BeginPlay()
{
    Super::BeginPlay();ABYMPlayerController* PC=Cast<ABYMPlayerController>(GetOwningPlayerController());
    if(!PC||!PC->IsLocalController()||!GEngine||!GEngine->GameViewport)return;
    SAssignNew(RootWidget,SBYMRoot).Controller(PC);GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(),20);
}
void ABYMHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if(auto* PC=Cast<ABYMPlayerController>(GetOwningPlayerController()))
    {PC->bWorldMapOpen=false;PC->bHostAdminOpen=false;PC->bChampionNameOpen=false;PC->bPointerOverGameUI=false;}
    if(RootWidget.IsValid()&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
    RootWidget.Reset();Super::EndPlay(EndPlayReason);
}
