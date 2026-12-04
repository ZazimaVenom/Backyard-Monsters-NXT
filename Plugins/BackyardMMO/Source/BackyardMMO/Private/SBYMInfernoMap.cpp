#include "SBYMInfernoMap.h"
#include "Dom/JsonObject.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace BYMInfernoMapDrawing
{
    constexpr double Width=1600.,Height=1200.,ViewWidth=700.,ViewHeight=385.;
    const FVector2D MiniOrigin(560,8),MiniSize(134,101);
    FString Str(const TSharedPtr<FJsonObject>& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    double Num(const TSharedPtr<FJsonObject>& O,const TCHAR* Key){double V=0;return O&&O->TryGetNumberField(Key,V)&&FMath::IsFinite(V)?V:0;}
    bool Flag(const TSharedPtr<FJsonObject>& O,const TCHAR* Key){bool V=false;return O&&O->TryGetBoolField(Key,V)&&V;}
    const TArray<TSharedPtr<FJsonValue>>& Entries(const TSharedPtr<FJsonObject>& O)
    {static const TArray<TSharedPtr<FJsonValue>> Empty;const TArray<TSharedPtr<FJsonValue>>* A=nullptr;return O&&O->TryGetArrayField(TEXT("entries"),A)&&A?*A:Empty;}
    FVector2D Point(const TSharedPtr<FJsonObject>& O){return FVector2D(Num(O,TEXT("x")),Num(O,TEXT("y")));}
    bool InMini(const FVector2D& P){return P.X>=MiniOrigin.X&&P.Y>=MiniOrigin.Y&&P.X<=MiniOrigin.X+MiniSize.X&&P.Y<=MiniOrigin.Y+MiniSize.Y;}
    FVector2D Clamp(const FVector2D& P){return FVector2D(FMath::Clamp(P.X,ViewWidth*.5,Width-ViewWidth*.5),FMath::Clamp(P.Y,ViewHeight*.5,Height-ViewHeight*.5));}
    FString Color(const TSharedPtr<FJsonObject>& E)
    {const FString C=Str(E,TEXT("pinColor"));if(C==TEXT("green")||C==TEXT("yellow")||C==TEXT("orange")||C==TEXT("red"))return C;return Str(E,TEXT("kind"))==TEXT("home")?TEXT("green"):Str(E,TEXT("kind"))==TEXT("wild")?TEXT("red"):TEXT("yellow");}
}
void SBYMInfernoMap::Construct(const FArguments& Args)
{
    MapData=Args._MapData;SelectedTarget=Args._SelectedTarget;BrushResolver=Args._BrushResolver;LabelFont=Args._LabelFont;
    OnTargetSelected=Args._OnTargetSelected;OnCenterChanged=Args._OnCenterChanged;Center=BYMInfernoMapDrawing::Clamp(Args._Center);
    SetClipping(EWidgetClipping::ClipToBounds);
}
FVector2D SBYMInfernoMap::ComputeDesiredSize(float Scale)const{return FVector2D(700,385);}
void SBYMInfernoMap::MoveCenter(const FVector2D& Point)
{Center=BYMInfernoMapDrawing::Clamp(Point);OnCenterChanged.ExecuteIfBound(Center);Invalidate(EInvalidateWidgetReason::Paint);}
void SBYMInfernoMap::CenterOn(const FVector2D& Point){MoveCenter(Point);}
void SBYMInfernoMap::MoveMinimap(const FVector2D& Point)
{using namespace BYMInfernoMapDrawing;MoveCenter(FVector2D((Point.X-MiniOrigin.X)*Width/MiniSize.X,(Point.Y-MiniOrigin.Y)*Height/MiniSize.Y));}
FString SBYMInfernoMap::TargetAt(const FVector2D& Point)const
{
    using namespace BYMInfernoMapDrawing;
    FString Best;double Distance=1.e10;
    for(const auto& V:Entries(MapData.Get()))if(V&&V->Type==EJson::Object)
    {const auto E=V->AsObject();const FVector2D D=Point-BYMInfernoMapDrawing::Point(E);if(FMath::Abs(D.X)<=35&&D.Y>=0&&D.Y<=74&&D.SizeSquared()<Distance){Distance=D.SizeSquared();Best=Str(E,TEXT("id"));}}
    return Best;
}
int32 SBYMInfernoMap::OnPaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& Cull,FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled)const
{
    using namespace BYMInfernoMapDrawing;
    const FVector2D Offset=FVector2D(ViewWidth*.5,ViewHeight*.5)-Center;
    auto Box=[&](const FString& Path,const FVector2D& P,const FVector2D& Size,int32 Z,const FLinearColor& Color=FLinearColor::White)
    {if(const FSlateBrush* Brush=BrushResolver?BrushResolver(Path):nullptr)FSlateDrawElement::MakeBox(Out,Z,Geometry.ToPaintGeometry(Size,FSlateLayoutTransform(P)),Brush,ESlateDrawEffect::None,Color);};
    auto Solid=[&](const FVector2D& P,const FVector2D& Size,int32 Z,const FLinearColor& Color)
    {FSlateDrawElement::MakeBox(Out,Z,Geometry.ToPaintGeometry(Size,FSlateLayoutTransform(P)),FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),ESlateDrawEffect::None,Color);};
    Box(TEXT("ui/inferno_maproom1.jpg"),Offset,FVector2D(Width,Height),Layer);
    for(const auto& V:Entries(MapData.Get()))if(V&&V->Type==EJson::Object)
    {
        const auto E=V->AsObject();const FVector2D P=Point(E)+Offset;const FString Id=Str(E,TEXT("id"));
        if(P.X<-50||P.Y<-75||P.X>ViewWidth+50||P.Y>ViewHeight+25)continue;
        const bool Selected=SelectedTarget.Get()==Id;const FString Kind=Str(E,TEXT("kind"));
        const int32 Variant=static_cast<int32>(GetTypeHash(Id)%5);
        if(Selected)Solid(P+FVector2D(-25,11),FVector2D(50,50),Layer+1,FLinearColor(1,.83,.24,.85));
        Box(TEXT("source_client/shapes/2717.png"),P+FVector2D(-22.19,13.56),FVector2D(44.88,44.88),Layer+3);
        Box(Kind==TEXT("wild")?TEXT("monsters/tribe_moloch_50.jpg"):TEXT("derived/inferno/map/portrait_placeholder.png"),P+FVector2D(-22,14),FVector2D(44,44),Layer+2);
        if(Kind==TEXT("home"))Box(TEXT("source_client/shapes/2725.png"),P+FVector2D(-7,0),FVector2D(29,36),Layer+5);
        else
        {
            Box(TEXT("source_client/images/2778_pin_shadow_pin_shadow.png"),P+FVector2D(-3,5),FVector2D(28,25),Layer+4);
            Box(FString::Printf(TEXT("derived/inferno/map/pin_%s_%d.png"),*Color(E),Variant),P+FVector2D(-8,0),FVector2D(21,25),Layer+5);
        }
        FString Name=(Kind==TEXT("home")?FString(TEXT("My Yard")):Str(E,TEXT("name"))).Left(32);
        double TextWidth=Name.Len()*7.;
        if(FSlateRenderer* Renderer=FSlateApplication::IsInitialized()?FSlateApplication::Get().GetRenderer():nullptr)
        {
            const auto Measure=Renderer->GetFontMeasureService();TextWidth=Measure->Measure(FText::FromString(Name),LabelFont,1.f).X;
            while(TextWidth>138.&&Name.Len()>2){Name=Name.LeftChop(2)+TEXT("…");TextWidth=Measure->Measure(FText::FromString(Name),LabelFont,1.f).X;}
        }
        const float NameWidth=FMath::Clamp(static_cast<float>(TextWidth+12),52.f,150.f);
        Box(Kind==TEXT("wild")?TEXT("source_client/shapes/2765.png"):TEXT("source_client/shapes/2719.png"),P+FVector2D(-NameWidth*.5,55.52),FVector2D(NameWidth,17.47),Layer+6);
        FSlateDrawElement::MakeText(Out,Layer+7,Geometry.ToPaintGeometry(FVector2D(NameWidth-8,18),FSlateLayoutTransform(P+FVector2D(-NameWidth*.5+4,55.52))),Name,LabelFont,ESlateDrawEffect::None,FLinearColor::White);
    }
    // The original miniature uses the same authored map, with a clipped white
    // viewport selector. Its source selector is 700x560 although the view is385high.
    Box(TEXT("source_client/shapes/2775.png"),MiniOrigin-FVector2D(3.5,3.5),FVector2D(138,106),Layer+10);
    Box(TEXT("source_client/shapes/2773.png"),MiniOrigin,MiniSize,Layer+8);
    for(const auto& V:Entries(MapData.Get()))if(V&&V->Type==EJson::Object)
    {const auto E=V->AsObject();const FVector2D P=Point(E);const FString C=Color(E);Solid(MiniOrigin+FVector2D(P.X/Width*MiniSize.X,P.Y/Height*MiniSize.Y)-FVector2D(2,2),FVector2D(4,4),Layer+10,C==TEXT("green")?FLinearColor::Green:C==TEXT("red")?FLinearColor::Red:C==TEXT("orange")?FLinearColor(1,.6,0,1):FLinearColor::Yellow);}
    const FVector2D SelectorSize(700./Width*MiniSize.X,560./Height*MiniSize.Y);
    const FVector2D Selector(MiniOrigin.X+(Center.X-ViewWidth*.5)/(Width-ViewWidth)*(MiniSize.X-SelectorSize.X),MiniOrigin.Y+(Center.Y-ViewHeight*.5)/(Height-ViewHeight)*(MiniSize.Y-SelectorSize.Y));
    Solid(Selector,SelectorSize,Layer+11,FLinearColor(1,1,1,.22));
    return Layer+12;
}
FReply SBYMInfernoMap::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
    PointerDown=PreviousPointer=G.AbsoluteToLocal(E.GetScreenSpacePosition());bDragging=true;bMoved=false;bMiniDrag=BYMInfernoMapDrawing::InMini(PointerDown);
    if(bMiniDrag)MoveMinimap(PointerDown);
    return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this),EFocusCause::Mouse);
}
FReply SBYMInfernoMap::OnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    if(!bDragging)return FReply::Unhandled();const FVector2D P=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    bMoved=bMoved||(P-PointerDown).SizeSquared()>16.;if(bMiniDrag)MoveMinimap(P);else if(bMoved)MoveCenter(Center-(P-PreviousPointer));PreviousPointer=P;return FReply::Handled();
}
FReply SBYMInfernoMap::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E)
{
    if(!bDragging||E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
    if(!bMoved&&!bMiniDrag){const FString Id=TargetAt(Center+G.AbsoluteToLocal(E.GetScreenSpacePosition())-FVector2D(350,192.5));if(!Id.IsEmpty())OnTargetSelected.ExecuteIfBound(Id);}
    bDragging=false;bMiniDrag=false;return FReply::Handled().ReleaseMouseCapture();
}
FReply SBYMInfernoMap::OnMouseWheel(const FGeometry& G,const FPointerEvent& E)
{MoveCenter(Center+FVector2D(0,-E.GetWheelDelta()*50.));return FReply::Handled();}
FReply SBYMInfernoMap::OnKeyDown(const FGeometry& G,const FKeyEvent& E)
{
    const FKey K=E.GetKey();FVector2D D=FVector2D::ZeroVector;
    if(K==EKeys::Left||K==EKeys::A)D.X=-45;else if(K==EKeys::Right||K==EKeys::D)D.X=45;
    else if(K==EKeys::Up||K==EKeys::W)D.Y=-45;else if(K==EKeys::Down||K==EKeys::S)D.Y=45;else return FReply::Unhandled();
    MoveCenter(Center+D);return FReply::Handled();
}
void SBYMInfernoMap::OnMouseCaptureLost(const FCaptureLostEvent& E){bDragging=false;bMiniDrag=false;SLeafWidget::OnMouseCaptureLost(E);}
