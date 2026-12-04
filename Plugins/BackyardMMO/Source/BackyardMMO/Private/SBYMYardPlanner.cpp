#include "SBYMYardPlanner.h"

#include "Dom/JsonObject.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace BYMPlannerDrawing
{
    constexpr double SourcePixelsPerCell = 20.;
    double Number(const TSharedPtr<FJsonObject>& O,const TCHAR* K,double Default=0.)
    {double V=Default;return O&&O->TryGetNumberField(K,V)&&FMath::IsFinite(V)?V:Default;}
    FString String(const TSharedPtr<FJsonObject>& O,const TCHAR* K)
    {FString V;if(O)O->TryGetStringField(K,V);return V;}
    bool Bool(const TSharedPtr<FJsonObject>& O,const TCHAR* K)
    {bool V=false;return O&&O->TryGetBoolField(K,V)&&V;}
    TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& O,const TCHAR* K)
    {const TSharedPtr<FJsonObject>* V=nullptr;return O&&O->TryGetObjectField(K,V)&&V?*V:nullptr;}
    const TArray<TSharedPtr<FJsonValue>>& Array(const TSharedPtr<FJsonObject>& O,const TCHAR* K)
    {static const TArray<TSharedPtr<FJsonValue>> Empty;const TArray<TSharedPtr<FJsonValue>>* V=nullptr;return O&&O->TryGetArrayField(K,V)&&V?*V:Empty;}
    FVector2D Position(const TSharedPtr<FJsonObject>& O){return FVector2D(Number(O,TEXT("x")),Number(O,TEXT("y")));}
    bool Overlaps(const FVector2D& A,double AS,const FVector2D& B,double BS)
    {return A.X<B.X+BS&&A.X+AS>B.X&&A.Y<B.Y+BS&&A.Y+AS>B.Y;}
}

void SBYMYardPlanner::Construct(const FArguments& Args)
{
    YardData=Args._YardData;PlannerData=Args._PlannerData;CanInteract=Args._CanInteract;
    BrushResolver=Args._BrushResolver;LabelFont=Args._LabelFont;OnMove=Args._OnMove;
    SetClipping(EWidgetClipping::ClipToBounds);
}

FVector2D SBYMYardPlanner::ComputeDesiredSize(float LayoutScaleMultiplier) const{return FVector2D(565.,425.);}
float SBYMYardPlanner::GetZoom() const
{
    using namespace BYMPlannerDrawing;
    const auto& Steps=Array(Object(PlannerData.Get(),TEXT("ui")),TEXT("zoomSteps"));
    const float Fallbacks[]={.3f,.75f,1.2f};
    return Steps.IsValidIndex(ZoomIndex)?FMath::Clamp(static_cast<float>(Steps[ZoomIndex]->AsNumber()),.1f,2.f):Fallbacks[ZoomIndex];
}
void SBYMYardPlanner::ZoomIn(){CancelSelection();ZoomIndex=FMath::Min(2,ZoomIndex+1);ClampCenter();Invalidate(EInvalidateWidgetReason::Paint);}
void SBYMYardPlanner::ZoomOut(){CancelSelection();ZoomIndex=FMath::Max(0,ZoomIndex-1);ClampCenter();Invalidate(EInvalidateWidgetReason::Paint);}
void SBYMYardPlanner::ToggleRanges(){bShowRanges=!bShowRanges;Invalidate(EInvalidateWidgetReason::Paint);}
void SBYMYardPlanner::CancelSelection(){SelectedId.Empty();PickupOffset=FVector2D::ZeroVector;Invalidate(EInvalidateWidgetReason::Paint);}
void SBYMYardPlanner::SetCommandResult(const FString& Message){Status=Message;CancelSelection();}
FString SBYMYardPlanner::GetInspectedBuildingId()const{return SelectedId.IsEmpty()?HoveredId:SelectedId;}

TSharedPtr<FJsonObject> SBYMYardPlanner::Building(const FString& Id)const
{
    using namespace BYMPlannerDrawing;
    for(const auto& V:Array(YardData.Get(),TEXT("buildings")))if(V&&V->Type==EJson::Object&&String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
    return nullptr;
}
TSharedPtr<FJsonObject> SBYMYardPlanner::Artwork(const TCHAR* Key)const
{return BYMPlannerDrawing::Object(BYMPlannerDrawing::Object(PlannerData.Get(),TEXT("presentation")),Key);}
TSharedPtr<FJsonObject> SBYMYardPlanner::Glyph(int32 Type,int32 Level)const
{
    using namespace BYMPlannerDrawing;const int32 Frame=Type==17?200+FMath::Max(1,Level):Type;
    for(const auto& V:Array(Object(PlannerData.Get(),TEXT("presentation")),TEXT("glyphs")))
        if(V&&V->Type==EJson::Object&&Number(V->AsObject(),TEXT("frame"))==Frame)return V->AsObject();
    return nullptr;
}
void SBYMYardPlanner::ClampCenter()
{
    using namespace BYMPlannerDrawing;const auto Y=YardData.Get();
    const FVector2D Minimum(Number(Y,TEXT("minX")),Number(Y,TEXT("minY")));
    const FVector2D Extent(Number(Y,TEXT("width"),75),Number(Y,TEXT("height"),60));
    const FVector2D HalfVisible=LastSize/(SourcePixelsPerCell*GetZoom()*2.);
    // At the small source zoom the whole plan is centered. At larger zooms,
    // keep the viewport inside a narrow terrain collar instead of black space.
    for(int32 Axis=0;Axis<2;++Axis)
    {
        const double Lo=Axis==0?Minimum.X:Minimum.Y,Size=Axis==0?Extent.X:Extent.Y;
        const double Half=Axis==0?HalfVisible.X:HalfVisible.Y;
        double& Value=Axis==0?Center.X:Center.Y;
        Value=Half*2.>=Size+4.?Lo+Size*.5:FMath::Clamp(Value,Lo-2.+Half,Lo+Size+2.-Half);
    }
}
FVector2D SBYMYardPlanner::WorldFromPointer(const FGeometry& Geometry,const FVector2D& ScreenPosition)const
{return Center+(Geometry.AbsoluteToLocal(ScreenPosition)-FVector2D(Geometry.GetLocalSize())*.5)/(BYMPlannerDrawing::SourcePixelsPerCell*GetZoom());}
FString SBYMYardPlanner::BuildingAt(const FVector2D& Position)const
{
    using namespace BYMPlannerDrawing;
    const auto& Items=Array(YardData.Get(),TEXT("buildings"));
    for(int32 I=Items.Num()-1;I>=0;--I)
    {
        if(!Items[I]||Items[I]->Type!=EJson::Object)continue;
        const auto B=Items[I]->AsObject();const auto P=BYMPlannerDrawing::Position(B);const double S=Number(B,TEXT("size"),1.);
        if(Position.X>=P.X&&Position.X<P.X+S&&Position.Y>=P.Y&&Position.Y<P.Y+S)return String(B,TEXT("id"));
    }
    for(const auto& V:Array(Object(YardData.Get(),TEXT("economy")),TEXT("mushrooms")))
    {
        if(!V||V->Type!=EJson::Object)continue;const auto M=V->AsObject();const auto P=BYMPlannerDrawing::Position(M);
        if(Position.X>=P.X&&Position.X<P.X+1.5&&Position.Y>=P.Y&&Position.Y<P.Y+1.5)return String(M,TEXT("id"));
    }
    return FString();
}
FString SBYMYardPlanner::PlacementReason()const
{
    using namespace BYMPlannerDrawing;const auto B=Building(SelectedId),Y=YardData.Get();
    if(!B)return TEXT("Choose a building to move.");
    if(!CanInteract.Get()||!Bool(PlannerData.Get(),TEXT("available")))return TEXT("Wait until your yard is ready.");
    if(!Bool(B,TEXT("canMove")))return String(B,TEXT("moveReason"));
    if(Position(B)!=OriginalPosition)return TEXT("This building moved. Pick it up again.");
    const double Size=Number(B,TEXT("size"),1.),MinX=Number(Y,TEXT("minX")),MinY=Number(Y,TEXT("minY"));
    if(PreviewPosition.X<MinX+1.||PreviewPosition.Y<MinY+1.
        ||PreviewPosition.X+Size>=MinX+Number(Y,TEXT("width"))||PreviewPosition.Y+Size>=MinY+Number(Y,TEXT("height")))
        return TEXT("Keep the whole building inside your yard border.");
    for(const auto& V:Array(Y,TEXT("buildings")))
    {
        if(!V||V->Type!=EJson::Object)continue;const auto Other=V->AsObject();
        if(String(Other,TEXT("id"))!=SelectedId&&Overlaps(PreviewPosition,Size,Position(Other),Number(Other,TEXT("size"),1.)))
            return TEXT("This position overlaps another building.");
    }
    for(const auto& V:Array(Object(Y,TEXT("economy")),TEXT("mushrooms")))
        if(V&&V->Type==EJson::Object&&Overlaps(PreviewPosition,Size,Position(V->AsObject()),1.5))return TEXT("Clear this mushroom before placing a building here.");
    return FString();
}
bool SBYMYardPlanner::IsPreviewValid()const{return !SelectedId.IsEmpty()&&PlacementReason().IsEmpty();}
void SBYMYardPlanner::UpdatePreview(const FVector2D& Position)
{
    if(SelectedId.IsEmpty())return;
    const FVector2D Proposed=Position+PickupOffset;
    // The established host uses 20-source-pixel integer cells. Never send
    // source quarter-cell positions that would invalidate existing saved yards.
    PreviewPosition=FVector2D(FMath::FloorToInt(Proposed.X),FMath::FloorToInt(Proposed.Y));
    Invalidate(EInvalidateWidgetReason::Paint);
}
void SBYMYardPlanner::ClickAt(const FVector2D& Position)
{
    using namespace BYMPlannerDrawing;
    if(!CanInteract.Get()||!Bool(PlannerData.Get(),TEXT("available")))return;
    Status.Empty();
    if(!SelectedId.IsEmpty())
    {
        UpdatePreview(Position);const FString Reason=PlacementReason();
        if(Reason.IsEmpty())
        {
            const FString Id=SelectedId;const FVector2D Target=PreviewPosition,Expected=OriginalPosition;
            CancelSelection();
            if(Target!=Expected)
            {
                Status=TEXT("Moving building…");
                OnMove.ExecuteIfBound(Id,static_cast<int32>(Target.X),static_cast<int32>(Target.Y),static_cast<int32>(Expected.X),static_cast<int32>(Expected.Y));
            }
        }
        else{Status=Reason;CancelSelection();} // Source invalid drop reverts.
        return;
    }
    const FString Id=BuildingAt(Position);const auto B=Building(Id);if(!B)return;
    if(!Bool(B,TEXT("canMove"))){Status=String(B,TEXT("moveReason"));return;}
    SelectedId=Id;OriginalPosition=BYMPlannerDrawing::Position(B);PreviewPosition=OriginalPosition;
    PickupOffset=OriginalPosition-Position;Invalidate(EInvalidateWidgetReason::Paint);
}
FString SBYMYardPlanner::GetStatusText()const
{
    using namespace BYMPlannerDrawing;
    if(!SelectedId.IsEmpty())
    {
        const FString Reason=PlacementReason();
        return Reason.IsEmpty()?TEXT("Click to place. Right-click or Esc to cancel."):Reason;
    }
    if(!Status.IsEmpty())return Status;
    const auto B=Building(HoveredId);
    if(B)
    {
        FString Text=String(B,TEXT("name"));
        if(Number(B,TEXT("level"))>0)Text=TEXT("Level ")+FString::FromInt(static_cast<int32>(Number(B,TEXT("level"))))+TEXT(" ")+Text;
        if(!Bool(B,TEXT("canMove")))Text+=TEXT(" — ")+String(B,TEXT("moveReason"));
        return Text;
    }
    for(const auto& V:Array(Object(YardData.Get(),TEXT("economy")),TEXT("mushrooms")))
        if(V&&V->Type==EJson::Object&&String(V->AsObject(),TEXT("id"))==HoveredId)
        {
            const FString Name=String(Object(PlannerData.Get(),TEXT("ui")),TEXT("mushroom"));return Name.IsEmpty()?FString(TEXT("Mushroom")):Name;
        }
    return TEXT("Click a building to pick it up, then click its new position. Drag to pan.");
}
void SBYMYardPlanner::Tick(const FGeometry& Geometry,double Time,float DeltaSeconds)
{
    SLeafWidget::Tick(Geometry,Time,DeltaSeconds);using namespace BYMPlannerDrawing;
    LastSize=Geometry.GetLocalSize();const auto Yard=YardData.Get();const FString Id=String(Yard,TEXT("id"));
    if(ViewedYard!=Id)
    {
        ViewedYard=Id;CancelSelection();HoveredId.Empty();Status.Empty();ZoomIndex=0;
        Center=FVector2D(Number(Yard,TEXT("minX"))+Number(Yard,TEXT("width"),75)*.5,Number(Yard,TEXT("minY"))+Number(Yard,TEXT("height"),60)*.5);
    }
    if(!SelectedId.IsEmpty())
    {
        const auto B=Building(SelectedId);
        if(!B||!Bool(B,TEXT("canMove"))||!CanInteract.Get()||!Bool(PlannerData.Get(),TEXT("available"))||Position(B)!=OriginalPosition)
        {CancelSelection();Status=TEXT("The yard changed. Pick the building up again.");}
    }
    ClampCenter();Invalidate(EInvalidateWidgetReason::Paint);
}
FReply SBYMYardPlanner::OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
    if(Event.GetEffectingButton()==EKeys::RightMouseButton)
    {CancelSelection();Status.Empty();return FReply::Handled().SetUserFocus(AsShared(),EFocusCause::Mouse);}
    if(Event.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Handled();
    bPointerDown=true;bPanned=false;PointerDown=PreviousPointer=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
    return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared(),EFocusCause::Mouse);
}
FReply SBYMYardPlanner::OnMouseButtonUp(const FGeometry& Geometry,const FPointerEvent& Event)
{
    if(Event.GetEffectingButton()==EKeys::LeftMouseButton)
    {
        if(bPointerDown&&!bPanned&&Geometry.IsUnderLocation(Event.GetScreenSpacePosition()))ClickAt(WorldFromPointer(Geometry,Event.GetScreenSpacePosition()));
        bPointerDown=false;bPanned=false;return FReply::Handled().ReleaseMouseCapture();
    }
    return FReply::Handled();
}
FReply SBYMYardPlanner::OnMouseMove(const FGeometry& Geometry,const FPointerEvent& Event)
{
    const FVector2D Pointer=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
    if(bPointerDown&&(bPanned||(Pointer-PointerDown).Size()>6.))
    {bPanned=true;Center-=(Pointer-PreviousPointer)/(BYMPlannerDrawing::SourcePixelsPerCell*GetZoom());ClampCenter();}
    PreviousPointer=Pointer;const FVector2D Position=WorldFromPointer(Geometry,Event.GetScreenSpacePosition());
    HoveredId=BuildingAt(Position);UpdatePreview(Position);return FReply::Handled();
}
FReply SBYMYardPlanner::OnMouseWheel(const FGeometry& Geometry,const FPointerEvent& Event)
{if(Event.GetWheelDelta()>0)ZoomIn();else if(Event.GetWheelDelta()<0)ZoomOut();return FReply::Handled();}
FReply SBYMYardPlanner::OnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(Event.GetKey()==EKeys::Escape){CancelSelection();Status.Empty();return FReply::Handled();}
    // Consume yard movement keys while the modal diagram has keyboard focus.
    if(Event.GetKey()==EKeys::W||Event.GetKey()==EKeys::A||Event.GetKey()==EKeys::S||Event.GetKey()==EKeys::D
        ||Event.GetKey()==EKeys::Left||Event.GetKey()==EKeys::Right||Event.GetKey()==EKeys::Up||Event.GetKey()==EKeys::Down)return FReply::Handled();
    return SLeafWidget::OnKeyDown(Geometry,Event);
}
void SBYMYardPlanner::OnFocusLost(const FFocusEvent& Event)
{CancelSelection();bPointerDown=false;bPanned=false;SLeafWidget::OnFocusLost(Event);}
void SBYMYardPlanner::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{bPointerDown=false;bPanned=false;SLeafWidget::OnMouseCaptureLost(Event);}

int32 SBYMYardPlanner::OnPaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& CullingRect,
    FSlateWindowElementList& Elements,int32 LayerId,const FWidgetStyle& Style,bool bParentEnabled)const
{
    using namespace BYMPlannerDrawing;const auto Yard=YardData.Get();const FVector2D Size=Geometry.GetLocalSize();
    const double Scale=SourcePixelsPerCell*GetZoom();const FLinearColor Tint=Style.GetColorAndOpacityTint();
    const FSlateBrush* White=FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    auto Screen=[&](const FVector2D& P){return (P-Center)*Scale+Size*.5;};
    auto Box=[&](const FVector2D& P,const FVector2D& S,const FLinearColor& Color,int32 Layer,const FSlateBrush* Brush=nullptr)
    {FSlateDrawElement::MakeBox(Elements,Layer,Geometry.ToPaintGeometry(S,FSlateLayoutTransform(P)),Brush?Brush:White,ESlateDrawEffect::None,Color*Tint);};
    auto Asset=[&](const FString& Path,const FVector2D& P,const FVector2D& S,int32 Layer,const FLinearColor& Color=FLinearColor::White)
    {
        const FSlateBrush* Brush=!Path.IsEmpty()&&BrushResolver?BrushResolver(Path):nullptr;
        if(Brush&&Brush->GetResourceObject())Box(P,S,Color,Layer,Brush);
    };
    auto Border=[&](const FVector2D& P,const FVector2D& S,const FLinearColor& Color,int32 Layer,float Thickness=1.f)
    {
        TArray<FVector2D> Points;Points.Add(P);Points.Add(P+FVector2D(S.X,0));Points.Add(P+S);Points.Add(P+FVector2D(0,S.Y));Points.Add(P);
        FSlateDrawElement::MakeLines(Elements,Layer,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color*Tint,true,Thickness);
    };
    // Exact source SWF: paper outside the white yard rectangles. The next
    // purchasable expansion is a half-opacity boundary behind the owned yard.
    Box(FVector2D::ZeroVector,Size,FLinearColor(237.f/255.f,229.f/255.f,194.f/255.f),LayerId);
    const FVector2D Min(Number(Yard,TEXT("minX")),Number(Yard,TEXT("minY")));
    const FVector2D Extent(Number(Yard,TEXT("width"),75),Number(Yard,TEXT("height"),60));
    const FVector2D Origin=Screen(Min),PlanSize=Extent*Scale;
    if(const auto Next=Object(PlannerData.Get(),TEXT("nextBounds")))
    {
        const FVector2D NextOrigin=Screen(FVector2D(Number(Next,TEXT("minX")),Number(Next,TEXT("minY"))));
        const FVector2D NextSize=FVector2D(Number(Next,TEXT("width")),Number(Next,TEXT("height")))*Scale;
        Asset(String(Artwork(TEXT("yardBoundary")),TEXT("texture")),NextOrigin,NextSize,LayerId+1,FLinearColor(1,1,1,.5f));
    }
    Box(Origin,PlanSize,FLinearColor::White,LayerId+2);
    Asset(String(Artwork(TEXT("yardBoundary")),TEXT("texture")),Origin,PlanSize,LayerId+3);
    Asset(String(Artwork(TEXT("mapBase")),TEXT("texture")),Origin,PlanSize,LayerId+3);
    const FVector2D Mid=Screen(Min+Extent*.5),CenterSize(20.*GetZoom(),20.*GetZoom());
    Asset(String(Artwork(TEXT("mapCenter")),TEXT("texture")),Mid-CenterSize*.5,CenterSize,LayerId+3);
    const auto& Buildings=Array(Yard,TEXT("buildings"));
    if(bShowRanges)for(const auto& V:Buildings)
    {
        if(!V||V->Type!=EJson::Object)continue;const auto B=V->AsObject();
        if(String(B,TEXT("plannerClass"))!=TEXT("tower")||Number(B,TEXT("plannerRange"))<=0)continue;
        const double Radius=Number(B,TEXT("plannerRange"))*GetZoom();const double Footprint=Number(B,TEXT("size"),1.);
        const FVector2D P=Screen((String(B,TEXT("id"))==SelectedId?PreviewPosition:Position(B))+FVector2D(Footprint,Footprint)*.5);
        const FString RangeTexture=String(Artwork(TEXT("range")),TEXT("texture"));
        if(!RangeTexture.IsEmpty())Asset(RangeTexture,P-FVector2D(Radius,Radius),FVector2D(Radius*2.,Radius*2.),LayerId+4);
        else
        {
            TArray<FVector2D> Points;for(int32 I=0;I<=64;++I){const double Angle=2.*PI*I/64.;Points.Add(P+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Radius);}
            FSlateDrawElement::MakeLines(Elements,LayerId+4,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.2f,.3f,.8f,.7f)*Tint,true,1.5f);
        }
    }
    auto DrawBuilding=[&](const TSharedPtr<FJsonObject>& B,bool Selected)
    {
        const FVector2D P=Screen(Selected?PreviewPosition:Position(B));const double Footprint=Number(B,TEXT("size"),1.);const FVector2D S(Footprint*Scale,Footprint*Scale);
        if(P.X+S.X<0||P.Y+S.Y<0||P.X>Size.X||P.Y>Size.Y)return;
        FString Texture=String(B,TEXT("plannerIconTexture"));if(Texture.IsEmpty())Texture=String(Glyph(static_cast<int32>(Number(B,TEXT("type"))),static_cast<int32>(Number(B,TEXT("level")))),TEXT("texture"));
        if(Selected)Box(P+FVector2D(4,4),S,FLinearColor(0,0,0,.35f),LayerId+6);
        Box(P,S,FLinearColor(.35f,.66f,.56f),LayerId+7);Asset(Texture,P,S,LayerId+8);
        if(!Bool(B,TEXT("canMove")))
        {
            const double LockSize=FMath::Clamp(S.X*.4,8.,26.);Asset(String(Artwork(TEXT("lock")),TEXT("texture")),P+(S-FVector2D(LockSize,LockSize))*.5,FVector2D(LockSize,LockSize),LayerId+10);
            Border(P,S,FLinearColor(.30f,.25f,.20f),LayerId+9,1.5f);
        }
        if(Selected)
        {
            const bool Valid=IsPreviewValid();Box(P,S,Valid?FLinearColor(.1f,1.f,.2f,.20f):FLinearColor(1.f,.1f,.05f,.42f),LayerId+11);
            if(!Valid)Asset(String(Artwork(TEXT("blocked")),TEXT("texture")),P,S,LayerId+12);
            Border(P,S,Valid?FLinearColor(.15f,1.f,.25f):FLinearColor(1.f,.12f,.05f),LayerId+13,2.f);
        }
        else if(String(B,TEXT("id"))==HoveredId)Asset(String(Artwork(TEXT("hover")),TEXT("texture")),P,S,LayerId+11);
    };
    for(const auto& V:Buildings)if(V&&V->Type==EJson::Object&&String(V->AsObject(),TEXT("id"))!=SelectedId)DrawBuilding(V->AsObject(),false);
    for(const auto& V:Array(Object(Yard,TEXT("economy")),TEXT("mushrooms")))
    {
        if(!V||V->Type!=EJson::Object)continue;const auto M=V->AsObject();const FVector2D P=Screen(Position(M)),S(1.5*Scale,1.5*Scale);
        Box(P,S,FLinearColor(.57f,.31f,.15f),LayerId+7);Asset(String(Glyph(7,1),TEXT("texture")),P,S,LayerId+8);
    }
    if(const auto B=Building(SelectedId))DrawBuilding(B,true);
    Asset(String(Artwork(TEXT("mapBorder")),TEXT("texture")),FVector2D::ZeroVector,Size,LayerId+14);
    return LayerId+15;
}
