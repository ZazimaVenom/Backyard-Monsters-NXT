#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "InputCoreTypes.h"
#include "Widgets/SLeafWidget.h"
class FJsonObject;
struct FSlateBrush;
DECLARE_DELEGATE_OneParam(FBYMInfernoTargetSelected,const FString&);
DECLARE_DELEGATE_OneParam(FBYMInfernoCenterChanged,const FVector2D&);

/** Source Inferno neighbour map. Independent of the surface hex territory map. */
class SBYMInfernoMap : public SLeafWidget
{
public:
    using FBrushResolver=TFunction<const FSlateBrush*(const FString&)>;
    SLATE_BEGIN_ARGS(SBYMInfernoMap):_Center(740,200){}
        SLATE_ATTRIBUTE(TSharedPtr<FJsonObject>,MapData)
        SLATE_ATTRIBUTE(FString,SelectedTarget)
        SLATE_ARGUMENT(FBrushResolver,BrushResolver)
        SLATE_ARGUMENT(FSlateFontInfo,LabelFont)
        SLATE_ARGUMENT(FVector2D,Center)
        SLATE_EVENT(FBYMInfernoTargetSelected,OnTargetSelected)
        SLATE_EVENT(FBYMInfernoCenterChanged,OnCenterChanged)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    void CenterOn(const FVector2D& Point);
    virtual FVector2D ComputeDesiredSize(float Scale)const override;
    virtual bool SupportsKeyboardFocus()const override{return true;}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool)const override;
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&)override;
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&)override;
    virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&)override;
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&)override;
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent&)override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&)override;
private:
    TAttribute<TSharedPtr<FJsonObject>> MapData;
    TAttribute<FString> SelectedTarget;
    FBrushResolver BrushResolver;
    FSlateFontInfo LabelFont;
    FBYMInfernoTargetSelected OnTargetSelected;
    FBYMInfernoCenterChanged OnCenterChanged;
    FVector2D Center=FVector2D(740,200),PreviousPointer=FVector2D::ZeroVector,PointerDown=FVector2D::ZeroVector;
    bool bDragging=false,bMoved=false,bMiniDrag=false;
    void MoveCenter(const FVector2D& Point);
    void MoveMinimap(const FVector2D& Point);
    FString TargetAt(const FVector2D& Point)const;
};
