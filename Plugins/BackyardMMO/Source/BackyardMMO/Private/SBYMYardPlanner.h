#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Widgets/SLeafWidget.h"

class FJsonObject;
struct FSlateBrush;

DECLARE_DELEGATE_FiveParams(FBYMPlannerMove, const FString&, int32, int32, int32, int32);

/** Original Cartesian yard planner. A picked building is only a local preview;
 * the owned controller submits one checked move when its second click lands. */
class SBYMYardPlanner : public SLeafWidget
{
public:
    using FBrushResolver = TFunction<const FSlateBrush*(const FString&)>;
    SLATE_BEGIN_ARGS(SBYMYardPlanner) {}
        SLATE_ATTRIBUTE(TSharedPtr<FJsonObject>, YardData)
        SLATE_ATTRIBUTE(TSharedPtr<FJsonObject>, PlannerData)
        SLATE_ATTRIBUTE(bool, CanInteract)
        SLATE_ARGUMENT(FBrushResolver, BrushResolver)
        SLATE_ARGUMENT(FSlateFontInfo, LabelFont)
        SLATE_EVENT(FBYMPlannerMove, OnMove)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args);
    virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual void Tick(const FGeometry& Geometry, double Time, float DeltaSeconds) override;
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;
    virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void OnFocusLost(const FFocusEvent& Event) override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override;

    void ZoomIn();
    void ZoomOut();
    bool CanZoomIn() const { return ZoomIndex < 2; }
    bool CanZoomOut() const { return ZoomIndex > 0; }
    void ToggleRanges();
    bool ShowsRanges() const { return bShowRanges; }
    void CancelSelection();
    void SetCommandResult(const FString& Message);
    FString GetStatusText() const;
    FString GetInspectedBuildingId() const;
    bool HasSelection() const { return !SelectedId.IsEmpty(); }
    // State queries also let native automation check the real interaction path.
    float GetZoom() const;
    FVector2D GetPreviewPosition() const { return PreviewPosition; }
    bool IsPreviewValid() const;

private:
    TAttribute<TSharedPtr<FJsonObject>> YardData, PlannerData;
    TAttribute<bool> CanInteract;
    FBrushResolver BrushResolver;
    FSlateFontInfo LabelFont;
    FBYMPlannerMove OnMove;
    FString ViewedYard, SelectedId, HoveredId, Status;
    FVector2D Center = FVector2D::ZeroVector;
    FVector2D LastSize = FVector2D(565.,425.);
    FVector2D PointerDown = FVector2D::ZeroVector, PreviousPointer = FVector2D::ZeroVector;
    FVector2D PickupOffset = FVector2D::ZeroVector, OriginalPosition = FVector2D::ZeroVector, PreviewPosition = FVector2D::ZeroVector;
    int32 ZoomIndex = 0;
    bool bShowRanges = false, bPointerDown = false, bPanned = false;

    TSharedPtr<FJsonObject> Building(const FString& Id) const;
    TSharedPtr<FJsonObject> Glyph(int32 Type, int32 Level) const;
    TSharedPtr<FJsonObject> Artwork(const TCHAR* Key) const;
    FVector2D WorldFromPointer(const FGeometry& Geometry, const FVector2D& ScreenPosition) const;
    FString BuildingAt(const FVector2D& Position) const;
    FString PlacementReason() const;
    void ClampCenter();
    void UpdatePreview(const FVector2D& Position);
    void ClickAt(const FVector2D& Position);
};
