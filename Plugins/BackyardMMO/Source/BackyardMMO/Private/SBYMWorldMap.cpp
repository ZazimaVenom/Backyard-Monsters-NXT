#include "SBYMWorldMap.h"
#include "BYMWorldMapViewRules.h"
#include "BYMPlanetPaint.h"

#include "Dom/JsonObject.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

namespace BYMMapDrawing
{
    constexpr double HexWidth=104.,HexHeight=68.,RowStride=50.;
    double Number(const TSharedPtr<FJsonObject>& Object,const TCHAR* Key,double Default=0.)
    {double Value=0.;return Object&&Object->TryGetNumberField(Key,Value)&&FMath::IsFinite(Value)?Value:Default;}
    FString String(const TSharedPtr<FJsonObject>& Object,const TCHAR* Key)
    {FString Value;if(Object)Object->TryGetStringField(Key,Value);return Value;}
    bool Bool(const TSharedPtr<FJsonObject>& Object,const TCHAR* Key)
    {bool Value=false;return Object&&Object->TryGetBoolField(Key,Value)&&Value;}
    TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& Parent,const TCHAR* Key)
    {const TSharedPtr<FJsonObject>* Value=nullptr;return Parent&&Parent->TryGetObjectField(Key,Value)&&Value?*Value:nullptr;}
    const TArray<TSharedPtr<FJsonValue>>& Array(const TSharedPtr<FJsonObject>& Parent,const TCHAR* Key)
    {static const TArray<TSharedPtr<FJsonValue>> Empty;const TArray<TSharedPtr<FJsonValue>>* Value=nullptr;return Parent&&Parent->TryGetArrayField(Key,Value)&&Value?*Value:Empty;}
    FVector2D Origin(int32 X,int32 Y){return FVector2D(X*HexWidth+(Y&1)*HexWidth*.5,Y*RowStride);}
}

void SBYMWorldMap::Construct(const FArguments& Args)
{
    MapData=Args._MapData;SelectedCell=Args._SelectedCell;BrushResolver=Args._BrushResolver;LabelFont=Args._LabelFont;
    OnCellSelected=Args._OnCellSelected;OnViewChanged=Args._OnViewChanged;
    Zoom=ZoomFrom=ZoomTarget=FMath::Clamp(Args._Zoom,BYMPlanet::MinZoom,BYMPlanet::MaxZoom);
    CenterPixels=BYMMapDrawing::Origin(Args._CenterX,Args._CenterY)+FVector2D(52.,34.);
    SetClipping(EWidgetClipping::ClipToBounds);
    const TSharedPtr<IPlugin> Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text;
    if(Plugin&&FFileHelper::LoadFileToString(Text,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/maproom-art.json"))))
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Artwork);
    ClampCenter();
    LastRequestedX=GetCenterX();LastRequestedY=GetCenterY();
}

FVector2D SBYMWorldMap::ComputeDesiredSize(float LayoutScaleMultiplier) const
{return FVector2D(320,240);}

int32 SBYMWorldMap::GetCenterY() const
{return FMath::Clamp(static_cast<int32>(FMath::RoundToInt((CenterPixels.Y-34.)/BYMMapDrawing::RowStride)),0,BYMWorldMapViewRules::Dimension(MapData.Get(),TEXT("height"))-1);}
int32 SBYMWorldMap::GetCenterX() const
{return FMath::Clamp(static_cast<int32>(FMath::RoundToInt((CenterPixels.X-52.-(GetCenterY()&1)*52.)/104.)),0,BYMWorldMapViewRules::Dimension(MapData.Get(),TEXT("width"))-1);}

void SBYMWorldMap::ClampCenter()
{
    const auto Data=MapData.Get();
    const double Width=BYMWorldMapViewRules::Dimension(Data,TEXT("width"));
    const double Height=BYMWorldMapViewRules::Dimension(Data,TEXT("height"));
    CenterPixels.X=FMath::Clamp(CenterPixels.X,52.,(Width-1.)*104.+104.);
    CenterPixels.Y=FMath::Clamp(CenterPixels.Y,34.,(Height-1.)*50.+34.);
}

void SBYMWorldMap::NotifyViewChanged()
{
    LastRequestedX=GetCenterX();LastRequestedY=GetCenterY();
    OnViewChanged.ExecuteIfBound(LastRequestedX,LastRequestedY,ZoomTarget);
    Invalidate(EInvalidateWidgetReason::Paint);
}

void SBYMWorldMap::CenterOn(int32 X,int32 Y)
{
    const auto Data=MapData.Get();
    CenterPixels=BYMMapDrawing::Origin(FMath::Clamp(X,0,BYMWorldMapViewRules::Dimension(Data,TEXT("width"))-1),FMath::Clamp(Y,0,BYMWorldMapViewRules::Dimension(Data,TEXT("height"))-1))+FVector2D(52.,34.);
    bAnchorZoom=false;
    ClampCenter();NotifyViewChanged();
}

void SBYMWorldMap::SetZoom(float Value)
{
    bAnchorZoom=false;
    ZoomFrom=Zoom;
    ZoomTarget=FMath::Clamp(Value,BYMPlanet::MinZoom,BYMPlanet::MaxZoom);
    ZoomElapsed=0.f;
    OnViewChanged.ExecuteIfBound(GetCenterX(),GetCenterY(),ZoomTarget);
    Invalidate(EInvalidateWidgetReason::Paint);
}

void SBYMWorldMap::StepZoom(int32 Direction)
{
    constexpr float Stops[]={.65f,.8f,1.f,1.2f,1.45f,1.7f,1.95f,2.25f};
    if(Direction>0)
    {
        for(float Stop:Stops)if(Stop>ZoomTarget+.001f){SetZoom(Stop);return;}
    }
    else if(Direction<0)
    {
        for(int32 I=UE_ARRAY_COUNT(Stops)-1;I>=0;--I)if(Stops[I]<ZoomTarget-.001f){SetZoom(Stops[I]);return;}
    }
}

void SBYMWorldMap::Tick(const FGeometry& Geometry,double Time,float DeltaSeconds)
{
    SLeafWidget::Tick(Geometry,Time,DeltaSeconds);
    const float Delta=FMath::Clamp(DeltaSeconds,0.f,.1f);
    AnimationTime+=Delta;
    if(!BYMMapDrawing::Bool(MapData.Get(),TEXT("available")))HeldKeys.Empty();
    const FVector2D Size(Geometry.GetLocalSize());
    if(ZoomElapsed<1.f)
    {
        ZoomElapsed=FMath::Min(1.f,ZoomElapsed+Delta/.28f);
        Zoom=FMath::Lerp(ZoomFrom,ZoomTarget,float(BYMPlanet::Smooth(ZoomElapsed)));
        FVector2D Offset;
        if(bAnchorZoom && BYMPlanet::FView(Size,Zoom).Unproject(ZoomLocal,Offset))
        {
            CenterPixels=ZoomWorld-Offset;
            ClampCenter();
        }
        if(ZoomElapsed>=1.f){bAnchorZoom=false;NotifyViewChanged();}
    }
    FVector2D Scroll=FVector2D::ZeroVector;
    if(HeldKeys.Contains(EKeys::Left)||HeldKeys.Contains(EKeys::A))Scroll.X-=1.;
    if(HeldKeys.Contains(EKeys::Right)||HeldKeys.Contains(EKeys::D))Scroll.X+=1.;
    if(HeldKeys.Contains(EKeys::Up)||HeldKeys.Contains(EKeys::W))Scroll.Y-=1.;
    if(HeldKeys.Contains(EKeys::Down)||HeldKeys.Contains(EKeys::S))Scroll.Y+=1.;
    if(!Scroll.IsNearlyZero())
    {
        bAnchorZoom=false;
        KeyScrollVelocity=FMath::Min(18.f,KeyScrollVelocity+Delta*10.f);
        CenterPixels+=Scroll.GetSafeNormal()*KeyScrollVelocity*(Delta*40.)/Zoom;
        ClampCenter();
    }
    else KeyScrollVelocity=8.f;
    if(LastRequestedX>=0 && (FMath::Abs(GetCenterX()-LastRequestedX)>=2 || FMath::Abs(GetCenterY()-LastRequestedY)>=2))
        NotifyViewChanged();
    if(bPointerInside && !bDragging)HoveredCell=Pick(Geometry,CursorScreen);
    Invalidate(EInvalidateWidgetReason::Paint);
}

FReply SBYMWorldMap::OnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(!BYMMapDrawing::Bool(MapData.Get(),TEXT("available")))return SLeafWidget::OnKeyDown(Geometry,Event);
    const FKey Key=Event.GetKey();
    if(Key==EKeys::Add||Key==EKeys::Equals){StepZoom(1);return FReply::Handled();}
    if(Key==EKeys::Subtract||Key==EKeys::Hyphen){StepZoom(-1);return FReply::Handled();}
    if(Key==EKeys::Left||Key==EKeys::Right||Key==EKeys::Up||Key==EKeys::Down||Key==EKeys::W||Key==EKeys::A||Key==EKeys::S||Key==EKeys::D)
    {HeldKeys.Add(Key);return FReply::Handled();}
    return SLeafWidget::OnKeyDown(Geometry,Event);
}

FReply SBYMWorldMap::OnKeyUp(const FGeometry& Geometry,const FKeyEvent& Event)
{
    if(HeldKeys.Remove(Event.GetKey())>0){NotifyViewChanged();return FReply::Handled();}
    return SLeafWidget::OnKeyUp(Geometry,Event);
}

void SBYMWorldMap::OnFocusLost(const FFocusEvent& Event)
{HeldKeys.Empty();KeyScrollVelocity=8.f;SLeafWidget::OnFocusLost(Event);}

void SBYMWorldMap::RefreshSites() const
{
    using namespace BYMMapDrawing;
    const auto Data=MapData.Get();
    if(Data==CachedSnapshot)return;
    CachedSnapshot=Data;
    Sites.Reset();
    if(!Bool(Data,TEXT("available")))return;
    const auto& Cells=Array(Data,TEXT("cells"));
    Sites.Reserve(Cells.Num());
    for(const auto& Value:Cells)
    {
        if(!Value||Value->Type!=EJson::Object)continue;
        FSite Site;
        Site.Cell=Value->AsObject();
        Site.Id=String(Site.Cell,TEXT("id"));
        Site.X=int32(Number(Site.Cell,TEXT("x")));
        Site.Y=int32(Number(Site.Cell,TEXT("y")));
        Site.Center=Origin(Site.X,Site.Y)+FVector2D(52,34);
        Site.Kind=int32(Number(Site.Cell,TEXT("kind"),100.));
        Site.Terrain=int32(Number(Site.Cell,TEXT("terrain")));
        Site.Tile=TileFor(Site.Terrain,Site.X,Site.Y);
        Sites.Add(MoveTemp(Site));
    }
    Sites.Sort([](const FSite& A,const FSite& B){return A.Y==B.Y ? A.X<B.X : A.Y<B.Y;});
}

FString SBYMWorldMap::Pick(const FGeometry& Geometry,const FVector2D& ScreenPosition) const
{
    const FVector2D Size(Geometry.GetLocalSize()), Local=Geometry.AbsoluteToLocal(ScreenPosition);
    FVector2D Offset;
    if(Local.X<0.||Local.Y<0.||Local.X>=Size.X||Local.Y>=Size.Y||
       !BYMPlanet::FView(Size,Zoom).Unproject(Local,Offset))return FString();
    return CellAt(CenterPixels+Offset);
}

FString SBYMWorldMap::CellAt(const FVector2D& WorldPixels) const
{
    RefreshSites();
    for(const FSite& Site:Sites)
    {
        const FVector2D Delta=WorldPixels-Site.Center;
        if(Delta.Y < -34.)break;
        if(BYMPlanet::InsideHex(Delta+FVector2D(52,34)))return Site.Id;
    }
    return FString();
}

TSharedPtr<FJsonObject> SBYMWorldMap::TileFor(int32 Altitude,int32 X,int32 Y) const
{
    using namespace BYMMapDrawing;
    const auto& Tiles=Array(Artwork,TEXT("tiles"));
    for(const auto& Value:Array(Artwork,TEXT("altitudeRanges")))
    {
        if(!Value||Value->Type!=EJson::Object)continue;
        const auto Range=Value->AsObject();
        if(Altitude<Number(Range,TEXT("start")))return nullptr;
        if(Altitude>Number(Range,TEXT("end")))continue;
        const auto& Choices=Array(Range,TEXT("tileIndices"));if(Choices.IsEmpty())return nullptr;
        uint32 Hash=static_cast<uint32>(Y*500+X);Hash^=Hash<<21;Hash^=Hash>>3;Hash^=Hash<<4;
        const int64 Signed=static_cast<int64>(static_cast<int32>(Hash));
        const int32 Choice=static_cast<int32>((Signed<0?-Signed:Signed)%Choices.Num());
        const int32 Index=static_cast<int32>(Choices[Choice]->AsNumber());
        return Tiles.IsValidIndex(Index)&&Tiles[Index]&&Tiles[Index]->Type==EJson::Object?Tiles[Index]->AsObject():nullptr;
    }
    return nullptr;
}

int32 SBYMWorldMap::OnPaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& CullingRect,
    FSlateWindowElementList& DrawElements,int32 LayerId,const FWidgetStyle& Style,bool bParentEnabled) const
{
    using namespace BYMMapDrawing;
    const FVector2D Size(Geometry.GetLocalSize());
    if(Size.X<=1.||Size.Y<=1.)return LayerId;
    RefreshSites();
    const auto Data=MapData.Get();
    const FString Selection=SelectedCell.Get();
    const FLinearColor Tint=Style.GetColorAndOpacityTint();
    const BYMPlanet::FView View(Size,Zoom);
    BYMPlanet::FMesh Mesh(Geometry,DrawElements,Tint);
    Mesh.Sky(View,Size,CenterPixels,AnimationTime,LayerId);
    const auto Background=Object(Artwork,TEXT("background"));
    const FSlateBrush* Grass=BrushResolver && Background ? BrushResolver(String(Background,TEXT("path"))) : nullptr;
    Mesh.Surface(View,CenterPixels,Grass&&Grass->GetResourceObject()?Grass:nullptr,LayerId+1,AnimationTime);
    const auto Icons=Object(Artwork,TEXT("icons")),Overlays=Object(Artwork,TEXT("overlays"));
    const FString Self=String(Data,TEXT("selfId"));
    const double Pulse=.5+.5*std::sin(4.*AnimationTime);

    // Ground cover and relationship pools follow the curved surface. Sprites
    // with vertical relief stand upright on the projected hex center.
    auto Ground=[&](const TSharedPtr<FJsonObject>& Asset,const FVector2D& Offset,int32 Layer,float Fade)
    {
        if(!Asset||!BrushResolver)return;
        const FSlateBrush* Brush=BrushResolver(String(Asset,TEXT("path")));
        if(!Brush||!Brush->GetResourceObject())return;
        const FVector2D Start=Offset+FVector2D(Number(Asset,TEXT("offsetX"))-52.,Number(Asset,TEXT("offsetY"))-34.);
        const double W=Number(Asset,TEXT("imageWidth")),H=Number(Asset,TEXT("imageHeight"));
        for(int32 Row=0;Row<=3;++Row)for(int32 Col=0;Col<=3;++Col)
        {
            const double U=Col/3.,V=Row/3.;
            const int32 N=Mesh.Vertices.Num();
            Mesh.Vertex(View.Project(Start+FVector2D(W*U,H*V)),FLinearColor(1.f,1.f,1.f,Fade),U,V);
            if(Col&&Row)Mesh.Quad(N-5,N-4,N,N-1);
        }
        Mesh.Flush(Layer,Brush);
    };

    struct FVisible
    {
        const FSite* Site;
        FVector2D Offset, Screen;
        double Distance, Scale;
        float Fade;
    };
    TArray<FVisible> Visible;
    Visible.Reserve(Sites.Num());
    for(const FSite& Site:Sites)
    {
        const FVector2D Offset=Site.Center-CenterPixels;
        const double R=View.Distance(Offset);
        if(R>=.97)continue;
        const FVector2D Screen=View.Project(Offset);
        const double Scale=View.SpriteScale(R);
        if(Screen.X<-110.*Scale||Screen.Y<-100.*Scale||Screen.X>Size.X+110.*Scale||Screen.Y>Size.Y+160.*Scale)continue;
        const float Fade=float(1.-BYMPlanet::Smooth((R-.78)/.19));
        Visible.Add(FVisible{&Site,Offset,Screen,R,Scale,Fade});
        if(Site.Tile&&Site.Terrain<51)Ground(Site.Tile,Offset,LayerId+2,Fade);
    }
    const FVector2D Corners[]={FVector2D(0,-34),FVector2D(52,-17),FVector2D(52,16),
        FVector2D(0,34),FVector2D(-52,16),FVector2D(-52,-17),FVector2D(0,-34)};
    auto Hex=[&](const FVisible& Item,int32 Layer,FLinearColor Color,float Thickness,double Factor,int32 Edges)
    {
        TArray<FVector2f> Points;
        Points.Reserve(Edges*2+1);
        for(int32 I=0;I<Edges;++I)
        {
            Points.Add(FVector2f(View.Project(Item.Offset+Corners[I]*Factor)));
            Points.Add(FVector2f(View.Project(Item.Offset+(Corners[I]+Corners[I+1])*(Factor*.5))));
        }
        Points.Add(FVector2f(View.Project(Item.Offset+Corners[Edges]*Factor)));
        Color.A*=Item.Fade;
        FSlateDrawElement::MakeLines(DrawElements,Layer,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color*Tint,true,Thickness);
    };
    // One copy of each shared edge. Ground highlights and ornamentation have
    // no gameplay authority and are never targets outside the host snapshot.
    for(const FVisible& Item:Visible)
    {
        Hex(Item,LayerId+3,FLinearColor(.68f,.9f,.48f,.24f),1.f,1.,3);
    }
    // Use the original rounded range path. Owned ranges stay visible; a
    // selected/hovered rival range is shown red without hiding distant terrain.
    auto DrawRange=[&](const TSharedPtr<FJsonObject>& Cell,bool bOwn)
    {
        const double Range=Number(Cell,TEXT("range"));if(Range<=0.)return;
        const int32 X=static_cast<int32>(Number(Cell,TEXT("x"))),Y=static_cast<int32>(Number(Cell,TEXT("y")));
        const FVector2D Center=Origin(X,Y)+FVector2D(52,34)-CenterPixels;
        TArray<FVector2f> Points;
        // Break the path whenever it leaves the hemisphere so two disjoint
        // arcs cannot turn into a chord across the whole planet.
        const FLinearColor Color=bOwn?FLinearColor(.08f,.45f,1.f,.61f):FLinearColor(1.f,.19f,.09f,.69f);
        auto FlushPath=[&]()
        {
            if(Points.Num()>1)
            {
                FSlateDrawElement::MakeLines(DrawElements,LayerId+4,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Color*Tint,true,4.f);
                FSlateDrawElement::MakeLines(DrawElements,LayerId+4,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(1.f,1.f,1.f,.76f)*Tint,true,1.f);
            }
            Points.Reset();
        };
        FVector2D Previous=FVector2D::ZeroVector;
        bool bFirst=true;
        auto Add=[&](const FVector2D& Point)
        {
            const int32 Steps=bFirst ? 1 : FMath::Clamp(int32(std::ceil((Point-Previous).Size()/33.)),1,96);
            if(bFirst)Previous=Point;
            for(int32 I=1;I<=Steps;++I)
            {
                const FVector2D Offset=Center+Previous+(Point-Previous)*(double(I)/Steps);
                if(View.Distance(Offset)<.93)Points.Add(FVector2f(View.Project(Offset)));
                else FlushPath();
            }
            bFirst=false;
            Previous=Point;
        };
        if(Range<2.)
        {
            for(int32 I=0;I<=48;++I){const double A=2.*PI*I/48.;Add(FVector2D(FMath::Cos(A)*(52.+Range*104.),FMath::Sin(A)*(25.+Range*50.)));}
        }
        else
        {
            const double C=Range==2.?26.:52.,W=Range*52.+26.,H=Range*50.+25.;
            auto Curve=[&](const FVector2D& A,const FVector2D& Control,const FVector2D& B)
            {for(int32 I=1;I<=8;++I){const double T=I/8.;Add(A*FMath::Square(1.-T)+Control*(2.*T*(1.-T))+B*FMath::Square(T));}};
            Add(FVector2D(-2*W+C,-C));Add(FVector2D(-W-C,-H+C));
            Curve(FVector2D(-W-C,-H+C),FVector2D(-W,-H),FVector2D(-W+2*C,-H));
            Add(FVector2D(W-2*C,-H));Curve(FVector2D(W-2*C,-H),FVector2D(W,-H),FVector2D(W+C,-H+C));
            Add(FVector2D(2*W-C,-C));Curve(FVector2D(2*W-C,-C),FVector2D(2*W,0),FVector2D(2*W-C,C));
            Add(FVector2D(W+C,H-C));Curve(FVector2D(W+C,H-C),FVector2D(W,H),FVector2D(W-2*C,H));
            Add(FVector2D(-W+2*C,H));Curve(FVector2D(-W+2*C,H),FVector2D(-W,H),FVector2D(-W-C,H-C));
            Add(FVector2D(-2*W+C,C));Curve(FVector2D(-2*W+C,C),FVector2D(-2*W,0),FVector2D(-2*W+C,-C));
        }
        FlushPath();
    };
    for(const FSite& Site:Sites)
    {
        if(Site.Kind==100)continue;
        if(Bool(Site.Cell,TEXT("owned")))DrawRange(Site.Cell,true);
        else if(Site.Id==Selection||Site.Id==HoveredCell)DrawRange(Site.Cell,false);
    }
    // Bounds are independent of world width and of the number of host accounts.
    const int32 InfoLayer=LayerId+8+Visible.Num()*8;
    int32 RowLayer=LayerId+7;
    const FString Home=String(Data,TEXT("homeCellId"));
    for(const FVisible& Item:Visible)
    {
        const FSite& Site=*Item.Site;
        const auto& Cell=Site.Cell;
        const int32 X=Site.X,Y=Site.Y,Kind=Site.Kind;
        const FString& Id=Site.Id;
        const bool bSelected=Id==Selection,bHover=Id==HoveredCell;
        const double Scale=Item.Scale;
        const FVector2D Position=Item.Screen-FVector2D(52.,34.)*Scale;
        const int32 CellLayer=RowLayer;
        RowLayer+=8;
        FLinearColor SpriteTint=Tint;
        SpriteTint.A*=Item.Fade;
        auto DrawAsset=[&](const TSharedPtr<FJsonObject>& Asset,const FVector2D& TopLeft,int32 Layer)
        {
            const FString Path=String(Asset,TEXT("path"));
            if(Path.IsEmpty()||!BrushResolver)return;
            const FSlateBrush* Brush=BrushResolver(Path);
            if(!Brush||!Brush->GetResourceObject())return;
            const FVector2D Extent(Number(Asset,TEXT("imageWidth")),Number(Asset,TEXT("imageHeight")));
            if(Extent.X<=0.||Extent.Y<=0.)return;
            FSlateDrawElement::MakeBox(DrawElements,Layer,Geometry.ToPaintGeometry(Extent*Scale,FSlateLayoutTransform(TopLeft)),Brush,ESlateDrawEffect::None,SpriteTint);
        };
        auto DrawAnchored=[&](const TSharedPtr<FJsonObject>& Asset,const FVector2D& TopLeft,int32 Layer)
        {
            if(Asset)DrawAsset(Asset,TopLeft+FVector2D(Number(Asset,TEXT("offsetX")),Number(Asset,TEXT("offsetY")))*Scale,Layer);
        };
        auto DrawSheetFrame=[&](const TSharedPtr<FJsonObject>& Asset,const FVector2D& TopLeft,int32 Layer,int32 Frame,bool bVertical)
        {
            const FString Path=String(Asset,TEXT("path"));if(Path.IsEmpty()||!BrushResolver)return;
            const FSlateBrush* Base=BrushResolver(Path);if(!Base||!Base->GetResourceObject())return;
            const int32 Frames=FMath::Clamp(static_cast<int32>(Number(Asset,TEXT("frames"),40)),1,40);
            const double FrameWidth=Number(Asset,TEXT("frameWidth"),100),FrameHeight=Number(Asset,TEXT("frameHeight"),110);
            if(FrameWidth<=0.||FrameHeight<=0.)return;
            Frame=FMath::Clamp(Frame,0,Frames-1);
            // Each source sheet frame has its own stable brush and UV region.
            const FString Key=Path+(bVertical?TEXT(":v:"):TEXT(":h:"))+FString::FromInt(Frame);
            TSharedPtr<FSlateBrush>& Brush=AnimationBrushes.FindOrAdd(Key);
            if(!Brush)
            {
                Brush=MakeShared<FSlateBrush>(*Base);
                Brush->SetUVRegion(bVertical
                    ?FBox2f(FVector2f(0.f,static_cast<float>(Frame)/Frames),FVector2f(1.f,static_cast<float>(Frame+1)/Frames))
                    :FBox2f(FVector2f(static_cast<float>(Frame)/Frames,0.f),FVector2f(static_cast<float>(Frame+1)/Frames,1.f)));
                Brush->SetImageSize(FVector2D(FrameWidth,FrameHeight));
            }
            const FVector2D Offset(Number(Asset,TEXT("offsetX")),Number(Asset,TEXT("offsetY")));
            FSlateDrawElement::MakeBox(DrawElements,Layer,Geometry.ToPaintGeometry(FVector2D(FrameWidth,FrameHeight)*Scale,FSlateLayoutTransform(TopLeft+Offset*Scale)),Brush.Get(),ESlateDrawEffect::None,SpriteTint);
        };
        if(Site.Tile && Site.Terrain>=51)
        {
            // As a canopy rolls over the limb it flattens onto the ground.
            // A crossfade keeps the original plant silhouettes out of the sky.
            const float Flat=float(BYMPlanet::Smooth((Item.Distance-.58)/.18));
            if(Flat>0.f)Ground(Site.Tile,Item.Offset,CellLayer,Item.Fade*Flat);
            if(Flat<1.f)
            {
                SpriteTint.A=Tint.A*Item.Fade*(1.f-Flat);
                DrawAnchored(Site.Tile,Position,CellLayer);
                SpriteTint.A=Tint.A*Item.Fade;
            }
        }
        if(Kind!=100)
        {
            const bool Own=Bool(Cell,TEXT("owned"))||(!Self.IsEmpty()&&String(Cell,TEXT("ownerId"))==Self);
            const FString HostRelationship=String(Cell,TEXT("relationship"));
            const TCHAR* Relationship=Own?TEXT("self"):HostRelationship==TEXT("ally")?TEXT("ally"):HostRelationship==TEXT("neutral")?TEXT("neutral"):TEXT("enemy");
            if(Kind!=104)Ground(Object(Overlays,Relationship),Item.Offset,LayerId+5,
                Item.Fade*float(.88+.12*std::sin(AnimationTime*2.5+X*.63+Y*.31)));
            const FString Buff=String(Cell,TEXT("buffEffect"));
            if(Scale>.48&&(Buff==TEXT("player")||Buff==TEXT("enemy")||Buff==TEXT("mixed")))
                // Source update increments before copying at the 40Hz display clock.
                DrawSheetFrame(Object(Object(Artwork,TEXT("strongholdEffects")),*Buff),Position,CellLayer+1,(static_cast<int32>(AnimationTime*40.)+1)%40,false);
            const bool FullyFortified=(Kind==101||Kind==102||Kind==103)&&Bool(Cell,TEXT("fullyFortified"));
            if(FullyFortified)DrawAnchored(Object(Icons,TEXT("fullyFortifiedBack")),Position,CellLayer+2);
            const TCHAR* IconKey=Kind==101?TEXT("playerBase"):Kind==102?TEXT("resourceCell"):Kind==103?TEXT("stronghold"):Kind==104?TEXT("fortification"):TEXT("wildMonsterBase");
            if(Kind==104&&Bool(Cell,TEXT("fortifiesParent")))
            {
                const int32 PX=static_cast<int32>(Number(Cell,TEXT("parentX"))),PY=static_cast<int32>(Number(Cell,TEXT("parentY")));
                if(PY==Y&&PX==X+1)IconKey=TEXT("fortificationEast");
                else if(PY==Y&&PX==X-1)IconKey=TEXT("fortificationWest");
                else if(PY==Y-1&&PX==X+(Y&1))IconKey=TEXT("fortificationNorthEast");
                else if(PY==Y-1&&PX==X-1+(Y&1))IconKey=TEXT("fortificationNorthWest");
                else if(PY==Y+1&&PX==X+(Y&1))IconKey=TEXT("fortificationSouthEast");
                else if(PY==Y+1&&PX==X-1+(Y&1))IconKey=TEXT("fortificationSouthWest");
            }
            DrawAnchored(Object(Icons,IconKey),Position,CellLayer+3);
            if(FullyFortified)DrawAnchored(Object(Icons,TEXT("fullyFortifiedFront")),Position,CellLayer+4);
            if(Kind==104&&!Bool(Cell,TEXT("isDestroyed")))DrawAnchored(Object(Object(Artwork,TEXT("fortificationLights")),Relationship),Position,CellLayer+4);
            if(Number(Cell,TEXT("shieldUntil"))>Number(Data,TEXT("now")))
            {
                const auto Shield=Object(Icons,TEXT("damageProtection"));
                DrawAsset(Shield,Position+FVector2D(Number(Shield,TEXT("offsetX")),Number(Shield,TEXT("offsetY")))*Scale,CellLayer+5);
            }
            const double Damage=Number(Cell,TEXT("damagePercent"),Number(Cell,TEXT("destructionPercent")));
            if(Damage>0.)
            {
                const int32 Frame=static_cast<int32>(FMath::FloorToInt(17.*FMath::Clamp(Damage*.01,0.,.99)));
                DrawSheetFrame(Object(Artwork,TEXT("damageBar")),Position+FVector2D(32,0)*Scale,CellLayer+5,Frame,true);
            }
            if((bHover||bSelected||Id==Home||(Scale>=1.12&&Item.Distance<.64&&Kind!=104)) && Item.Distance<.84)
            {
                FString Label=String(Cell,TEXT("name"));
                if(Label.IsEmpty())Label=String(Cell,TEXT("ownerName"));
                if(!bHover&&!bSelected)
                {
                    if(Kind==1)Label=TEXT("Tribe");
                    else if(Kind==102)Label=TEXT("Outpost");
                }
                const FString LevelTag=FString::Printf(TEXT(" (%d)"),static_cast<int32>(Number(Cell,TEXT("level"))));
                FString BaseName=Label;
                Label+=LevelTag;
                // Labels use a fixed legible type size, with dynamic width at close range.
                const double Limit=bHover||bSelected||Id==Home ? 162. : FMath::Clamp(Scale*85.,74.,154.);
                double LabelWidth=Label.Len()*7.;
                FSlateRenderer* Renderer=FSlateApplication::IsInitialized()?FSlateApplication::Get().GetRenderer():nullptr;
                if(Renderer)
                {
                    const auto Measure=Renderer->GetFontMeasureService();
                    LabelWidth=Measure->Measure(FText::FromString(Label),LabelFont,1.f).X;
                    while(LabelWidth>Limit&&BaseName.Len()>1)
                    {
                        BaseName=BaseName.LeftChop(1);
                        Label=BaseName+TEXT("…")+LevelTag;
                        LabelWidth=Measure->Measure(FText::FromString(Label),LabelFont,1.f).X;
                    }
                }
                const FVector2D LabelPosition=Item.Screen+FVector2D(-LabelWidth*.5,19.*Scale);
                const int32 TextLayer=InfoLayer+(bSelected||bHover?4:2);
                FSlateDrawElement::MakeBox(DrawElements,TextLayer-1,Geometry.ToPaintGeometry(FVector2D(LabelWidth+8.,18.),FSlateLayoutTransform(LabelPosition-FVector2D(4.,1.))),
                    FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),ESlateDrawEffect::None,FLinearColor(.005f,.012f,.022f,.72f)*SpriteTint);
                const FLinearColor TextColor=Id==Home?FLinearColor(.55f,.9f,1.f):bSelected?FLinearColor(1.f,.86f,.34f):FLinearColor::White;
                FSlateDrawElement::MakeText(DrawElements,TextLayer,Geometry.ToPaintGeometry(FVector2D(LabelWidth+2.,20.),FSlateLayoutTransform(LabelPosition)),Label,LabelFont,ESlateDrawEffect::None,TextColor*SpriteTint);
            }
        }
        if(bSelected||bHover)
        {
            const FLinearColor Accent=bSelected?FLinearColor(1.f,.7f,.08f):FLinearColor(.74f,1.f,.91f);
            Hex(Item,InfoLayer-1,FLinearColor(.016f,.04f,.012f,.7f),4.5f,1.,6);
            Hex(Item,InfoLayer,Accent,bSelected?2.6f:1.75f,1.,6);
            if(bSelected)
            {
                Hex(Item,InfoLayer,FLinearColor(1.f,.88f,.41f,float(.34+.42*Pulse)),1.f,1.10+.08*Pulse,6);
                const FVector2D P=Item.Screen-FVector2D(0.,44.*Scale+6.+4.*Pulse);
                TArray<FVector2f> Points;
                Points.Add(FVector2f(P+FVector2D(-7.,-5.)));
                Points.Add(FVector2f(P+FVector2D(0.,1.)));
                Points.Add(FVector2f(P+FVector2D(7.,-5.)));
                FSlateDrawElement::MakeLines(DrawElements,InfoLayer,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,FLinearColor(.075f,.035f,.01f)*SpriteTint,true,6.f);
                FSlateDrawElement::MakeLines(DrawElements,InfoLayer,Geometry.ToPaintGeometry(),Points,ESlateDrawEffect::None,Accent*SpriteTint,true,3.f);
            }
        }
    }
    // Small, staggered beacon reflections and fireflies share one triangle
    // batch. Positions are keyed to real cells so dragging never reseeds them.
    for(const FVisible& Item:Visible)
    {
        if(Item.Distance>.76||Item.Scale<.42)continue;
        const FSite& Site=*Item.Site;
        const double Phase=Site.X*7.31+Site.Y*11.7;
        const double S=Item.Scale;
        const float Fade=float(BYMPlanet::Smooth((.76-Item.Distance)/.16));
        if(Site.Kind==104&&!Bool(Site.Cell,TEXT("isDestroyed")))
        {
            const float Glint=Fade*float(std::pow(.5+.5*std::sin(AnimationTime*2.6+Phase),5.));
            const FVector2D P=Item.Screen-FVector2D(0.,19.)*S;
            Mesh.Glow(P,8.*S,5.*S,FLinearColor(.93f,.97f,1.f,.34f*Glint),12);
            Mesh.Glow(P,3.*S,1.8*S,FLinearColor(1.f,1.f,1.f,.85f*Glint),8);
        }
        else if(Site.Kind==100&&Site.Tile&&(Site.X+Site.Y)%3==0)
        {
            const double T=Phase+AnimationTime*1.07;
            const FVector2D P=Item.Screen+FVector2D(26.*std::cos(T*.61),-19.+9.*std::sin(T))*S;
            const float Sparkle=Fade*float(.5+.5*std::sin(T*2.3));
            Mesh.Glow(P,5.*S,5.*S,FLinearColor(.76f,1.f,.12f,.35f*Sparkle),10);
            Mesh.Glow(P,1.7*S,1.7*S,FLinearColor(1.f,1.f,.48f,Sparkle),8);
        }
    }
    Mesh.Flush(InfoLayer-2);
    Mesh.Atmosphere(View,AnimationTime,InfoLayer+5);
    return InfoLayer+5;
}

FReply SBYMWorldMap::OnMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
    const FKey Button=Event.GetEffectingButton();
    if(bDragging||!BYMMapDrawing::Bool(MapData.Get(),TEXT("available"))||
        (Button!=EKeys::LeftMouseButton && Button!=EKeys::RightMouseButton && Button!=EKeys::MiddleMouseButton))return FReply::Unhandled();
    bDragging=true;bMoved=false;bAnchorZoom=false;
    HoveredCell.Empty();DragButton=Button;
    PointerDown=PreviousPointer=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
    return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this),EFocusCause::Mouse,false);
}

FReply SBYMWorldMap::OnMouseMove(const FGeometry& Geometry,const FPointerEvent& Event)
{
    CursorScreen=Event.GetScreenSpacePosition();bPointerInside=true;
    if(bDragging&&HasMouseCapture())
    {
        const FVector2D Pointer=Geometry.AbsoluteToLocal(CursorScreen);
        bMoved=bMoved||(Pointer-PointerDown).SizeSquared()>16.;
        if(bMoved)
        {
            const BYMPlanet::FView View(FVector2D(Geometry.GetLocalSize()),Zoom);
            FVector2D A,B;
            const FVector2D Tangent=View.TangentDelta(Pointer-PreviousPointer);
            FVector2D Change=Tangent;
            if(View.Unproject(PreviousPointer,A)&&View.Unproject(Pointer,B))
            {
                Change=B-A;
                const double MaxStep=Tangent.Size()*2.5;
                if(Change.Size()>MaxStep)Change=Change.GetSafeNormal()*MaxStep;
            }
            CenterPixels-=Change;
            ClampCenter();
            PreviousPointer=Pointer;
            if(FMath::Abs(GetCenterX()-LastRequestedX)>=2||FMath::Abs(GetCenterY()-LastRequestedY)>=2)NotifyViewChanged();
        }
        Invalidate(EInvalidateWidgetReason::Paint);return FReply::Handled();
    }
    HoveredCell=Pick(Geometry,CursorScreen);
    return FReply::Handled();
}

FReply SBYMWorldMap::OnMouseButtonUp(const FGeometry& Geometry,const FPointerEvent& Event)
{
    if(!HasMouseCapture()||!bDragging||Event.GetEffectingButton()!=DragButton)return FReply::Unhandled();
    const FVector2D Pointer=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
    bMoved=bMoved||(Pointer-PointerDown).SizeSquared()>16.;
    if(!bMoved&&DragButton==EKeys::LeftMouseButton)
    {
        const FString Id=Pick(Geometry,Event.GetScreenSpacePosition());
        if(!Id.IsEmpty())OnCellSelected.ExecuteIfBound(Id);
    }
    if(bMoved)NotifyViewChanged();
    bDragging=false;
    return FReply::Handled().ReleaseMouseCapture();
}

FReply SBYMWorldMap::OnMouseWheel(const FGeometry& Geometry,const FPointerEvent& Event)
{
    if(bDragging||Event.GetWheelDelta()==0.f||!BYMMapDrawing::Bool(MapData.Get(),TEXT("available")))return FReply::Handled();
    const FVector2D Size(Geometry.GetLocalSize());
    ZoomLocal=Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
    FVector2D Offset,EndOffset;
    StepZoom(Event.GetWheelDelta()>0.f?1:-1);
    bAnchorZoom=BYMPlanet::FView(Size,Zoom).Unproject(ZoomLocal,Offset)
        && BYMPlanet::FView(Size,ZoomTarget).Unproject(ZoomLocal,EndOffset);
    if(bAnchorZoom)ZoomWorld=CenterPixels+Offset;
    return FReply::Handled();
}

void SBYMWorldMap::OnMouseLeave(const FPointerEvent& Event)
{
    bPointerInside=false;
    HoveredCell.Empty();
    SLeafWidget::OnMouseLeave(Event);
}

void SBYMWorldMap::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
    bDragging=false;bMoved=false;
    SLeafWidget::OnMouseCaptureLost(Event);
}
