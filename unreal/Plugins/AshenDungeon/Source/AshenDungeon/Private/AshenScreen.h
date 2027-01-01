#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;
class SVerticalBox;
class UAshenGame;

enum class EAshenPage : uint8
{
	Heroes,
	Merchant,
	Stash,
	Gear,
	Gate,
	Kennel,
	Options,
};

DECLARE_DELEGATE_OneParam(FAshenEnterDungeon, int32 /*Floor*/);

/** The game's menus: character slots, merchant, stash, gear and the dungeon gate. */
class SAshenScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenScreen) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		SLATE_ARGUMENT(EAshenPage, Page)
		SLATE_EVENT(FSimpleDelegate, OnClose)
		/** Something worn changed, or another character was chosen. */
		SLATE_EVENT(FSimpleDelegate, OnChanged)
		SLATE_EVENT(FAshenEnterDungeon, OnEnter)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	void Rebuild();
	void BuildHeroes();
	void BuildMerchant();
	void BuildStash();
	void BuildGate();
	void BuildKennel();

	void Heading(const FString& Text);
	void Line(const FString& Text, const FLinearColor& Color = FLinearColor::White);
	/** A line of text with a button after it. */
	void Row(const FString& Text, const FLinearColor& Color, const FString& Button, TFunction<void()> Action);
	TSharedRef<SWidget> MakeButton(const FString& Label, TFunction<void()> Action);
	bool CanClose() const;

	TWeakObjectPtr<UAshenGame> Game;
	EAshenPage Page = EAshenPage::Heroes;
	FSimpleDelegate OnClose;
	FSimpleDelegate OnChanged;
	FAshenEnterDungeon OnEnter;

	TSharedPtr<SVerticalBox> Body;
	TSharedPtr<SEditableTextBox> NameBox;
	/** The slot a new hero is being made in, and the slot awaiting a second click to delete. */
	int32 Creating = INDEX_NONE;
	int32 Deleting = INDEX_NONE;
};
