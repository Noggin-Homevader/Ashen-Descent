#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SBorder;
class UAshenGame;

DECLARE_DELEGATE_OneParam(FAshenLeaveTo, int32 /*0 the heroes, 1 the title, 2 out of the game*/);

/** A.D's Options window: graphics, screen, sound, play, interface and keys, each on its own tab. */
class SAshenSettings : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenSettings) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		/** Somewhere that leaving loses what was found. */
		SLATE_ARGUMENT(bool, Below)
		SLATE_ARGUMENT(int32, Tab)
		SLATE_EVENT(FSimpleDelegate, OnClose)
		/** The hero's own body changed. */
		SLATE_EVENT(FSimpleDelegate, OnChanged)
		/** The keys changed. */
		SLATE_EVENT(FSimpleDelegate, OnKeys)
		SLATE_EVENT(FSimpleDelegate, OnArrange)
		SLATE_EVENT(FAshenLeaveTo, OnLeave)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Rebuild();
	void BuildPicture();
	void BuildScreen();
	void BuildSound();
	void BuildPlay();
	void BuildInterface();
	void BuildKeys();
	void Section(const FString& Name);
	void Line(const FString& Label, TSharedRef<SWidget> Control, const FString& Hint = FString());
	void Pick(const FString& Label, const TArray<FString>& Names, int32 Current, TFunction<void(int32)> Take, const FString& Hint = FString(), const TArray<FLinearColor>* Dots = nullptr);
	void Switch(const FString& Label, bool bNow, TFunction<void(bool)> Take, const FString& Hint = FString());
	void Slide(const FString& Label, float Least, float Most, float Step, TFunction<float()> Read, TFunction<void(float)> Take, TFunction<FString(float)> Words, const FString& Hint = FString());
	/** Gives a key to whatever is waiting for one, and what it did before takes the old key. */
	bool Take(const FKey& Key);
	void Changed();

	TWeakObjectPtr<UAshenGame> Game;
	bool bBelow = false;
	int32 Tab = 0;
	FString Waiting;
	int32 Leaving = INDEX_NONE;
	FSimpleDelegate OnClose, OnChanged, OnKeys, OnArrange;
	FAshenLeaveTo OnLeave;
	TSharedPtr<class SVerticalBox> Body;
	TSharedPtr<class SHorizontalBox> Tabs, Foot;
	TSharedPtr<class SScrollBox> Page;
};

/** Drags the parts of the screen to where they are wanted. */
class SAshenArrange : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenArrange) {}
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override { return FCursorReply::Cursor(EMouseCursor::GrabHand); }

private:
	FSimpleDelegate OnClose;
	int32 Held = INDEX_NONE;
};
