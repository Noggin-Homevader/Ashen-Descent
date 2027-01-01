#pragma once

#include "CoreMinimal.h"
#include "Input/DragAndDrop.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCompoundWidget.h"

/** A skill on its way to the bar, carried by the mouse. */
class FAshenCarried : public FDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FAshenCarried, FDragDropOperation)
	FName Skill;
	const FSlateBrush* Seen = nullptr;

	static TSharedRef<FAshenCarried> New(FName InSkill, const FSlateBrush* InSeen)
	{
		TSharedRef<FAshenCarried> Made = MakeShared<FAshenCarried>();
		Made->Skill = InSkill;
		Made->Seen = InSeen;
		Made->Construct();
		return Made;
	}
	virtual TSharedPtr<SWidget> GetDefaultDecorator() const override
	{
		return SNew(SBox).WidthOverride(46.f).HeightOverride(46.f)[SNew(SImage).Image(Seen)];
	}
};

/** Something that can be clicked, picked up when it holds a skill, and dropped on when it is a place for one. */
class SAshenGrip : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenGrip) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(FName, Skill)
		SLATE_ARGUMENT(const FSlateBrush*, Seen)
		SLATE_ARGUMENT(TFunction<void()>, OnPress)
		SLATE_ARGUMENT(TFunction<void()>, OnRightPress)
		SLATE_ARGUMENT(TFunction<void(FName)>, OnPut)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Skill = Args._Skill;
		Seen = Args._Seen;
		OnPress = Args._OnPress;
		OnRightPress = Args._OnRightPress;
		OnPut = Args._OnPut;
		SetCursor(EMouseCursor::Hand);
		ChildSlot[Args._Content.Widget];
	}
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() == EKeys::RightMouseButton && OnRightPress)
		{
			// Whatever is done may take this very widget away.
			const TFunction<void()> Do = OnRightPress;
			Do();
			return FReply::Handled();
		}
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		bDown = true;
		return Skill.IsNone() ? FReply::Handled() : FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
	}
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (bDown && Event.GetEffectingButton() == EKeys::LeftMouseButton && OnPress)
		{
			bDown = false;
			const TFunction<void()> Do = OnPress;
			Do();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
	virtual FReply OnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		bDown = false;
		return FReply::Handled().BeginDragDrop(FAshenCarried::New(Skill, Seen));
	}
	virtual FReply OnDrop(const FGeometry& Geometry, const FDragDropEvent& Event) override
	{
		const TSharedPtr<FAshenCarried> Carried = Event.GetOperationAs<FAshenCarried>();
		if (!Carried.IsValid() || !OnPut)
		{
			return FReply::Unhandled();
		}
		const TFunction<void(FName)> Do = OnPut;
		Do(Carried->Skill);
		return FReply::Handled();
	}

private:
	FName Skill;
	const FSlateBrush* Seen = nullptr;
	TFunction<void()> OnPress, OnRightPress;
	TFunction<void(FName)> OnPut;
	bool bDown = false;
};
