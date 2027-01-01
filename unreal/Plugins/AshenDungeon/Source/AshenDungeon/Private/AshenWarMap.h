#pragma once

#include "CoreMinimal.h"
#include "AshenSave.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class AAshenTown;
class ACameraActor;
class SBox;

DECLARE_DELEGATE_OneParam(FAshenPlan, FName /*Raid*/);

/**
 * The War Table looked down on from above. The wheel leans in, a drag moves along the board, and whatever the pointer
 * is over tells of itself: the four raids and the six towns. A click on a raid opens its plans.
 */
class SAshenWarMap : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenWarMap) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		SLATE_ARGUMENT(AAshenTown*, Town)
		SLATE_ARGUMENT(ACameraActor*, Eye)
		SLATE_EVENT(FAshenPlan, OnPlan)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;
	virtual void Tick(const FGeometry& Geometry, const double Now, const float DeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** Where the camera is over the board, kept while the plans are open. */
	static FVector2D Over;
	static float High;

	/** For testing: points at a place by name, or leans in: "at skarn", "at T1", "zoom 160", "plan ash". */
	static FString Poke(const FString& What);

private:
	static TWeakPtr<SAshenWarMap> Open_;
	/** One place on the board: a raid by its key, or a town as T and its number. */
	struct FSpot { FName Key; FString Name; FVector At; float Wide; bool bRaid; };
	TArray<FSpot> Spots;
	TWeakObjectPtr<UAshenGame> Game;
	TWeakObjectPtr<AAshenTown> Town;
	TWeakObjectPtr<ACameraActor> Eye;
	FAshenPlan OnPlan;
	FSimpleDelegate OnClose;
	TSharedPtr<SBox> Card;
	FName Seen;
	FVector2D Goal = FVector2D::ZeroVector, Mouse = FVector2D::ZeroVector, Pressed = FVector2D::ZeroVector;
	float GoalHigh = 300.f;
	bool bDrag = false, bMoved = false, bPoked = false;
	TArray<TSharedPtr<FSlateBrush>> Brushes;
	TArray<TStrongObjectPtr<UTexture2D>> Pictures;

	/** Where a place on the board is on this widget. */
	bool ToScreen(const FGeometry& Geometry, const FVector& World, FVector2D& Out) const;
	void Tell(FName Key);
	void Clamp();
};
