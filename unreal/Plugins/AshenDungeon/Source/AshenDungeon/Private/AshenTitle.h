#pragma once

#include "CoreMinimal.h"
#include "AshenSave.h"
#include "Widgets/SCompoundWidget.h"

class SVerticalBox;

/** The opening of the game: the title, the vault of heroes, shaping a new one, and choosing a calling. */
enum class EAshenDoor : uint8 { Title, Vault, Person, Calling };

DECLARE_DELEGATE_ThreeParams(FAshenShowFigure, EAshenDoor, const FAshenPerson&, FName);
DECLARE_DELEGATE_OneParam(FAshenTurnFigure, float);

class SAshenTitle : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenTitle) : _Game(nullptr), _Door(EAshenDoor::Title) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		SLATE_ARGUMENT(EAshenDoor, Door)
		/** The page has changed, or the figure on it. */
		SLATE_EVENT(FAshenShowFigure, OnFigure)
		SLATE_EVENT(FAshenTurnFigure, OnTurn)
		/** Close to the face, or the whole of them. */
		SLATE_EVENT(FAshenTurnFigure, OnNear)
		/** A hero has been chosen and the game can begin. */
		SLATE_EVENT(FSimpleDelegate, OnBegin)
		/** Leaves without choosing; only offered to somebody already playing. */
		SLATE_EVENT(FSimpleDelegate, OnLeave)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	/** For testing: opens a page as a click would. */
	void Go(EAshenDoor To);
	void SetPerson(const FAshenPerson& New) { Person = New; Go(Door); }
	void PickCalling(FName Path);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out, int32 Layer,
		const FWidgetStyle& Style, bool bEnabled) const override;

private:
	TSharedRef<SWidget> BuildTitle();
	TSharedRef<SWidget> BuildVault();
	TSharedRef<SWidget> BuildPerson();
	TSharedRef<SWidget> BuildCalling();
	/** A page over the lit figure: a heading, what is chosen from at the right, and the ways on along the bottom. */
	TSharedRef<SWidget> Page(const FString& Heading, const FString& Under, TSharedRef<SWidget> Choices, float Width, TSharedRef<SWidget> Foot);
	void Begin();
	void Tell();

	TWeakObjectPtr<UAshenGame> Game;
	EAshenDoor Door = EAshenDoor::Title;
	FAshenPerson Person;
	FString Called;
	FName Calling;
	FString Role = TEXT("T");
	int32 Slot = 0;
	int32 Deleting = INDEX_NONE;
	bool bTurning = false;
	bool bNear = false;
	FAshenShowFigure OnFigure;
	FAshenTurnFigure OnTurn, OnNear;
	FSimpleDelegate OnBegin, OnLeave;
};

/** Words that come up over the world and go again: the name of a floor, or of the town. */
class SAshenCard : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenCard) {}
		SLATE_ARGUMENT(FString, Heading)
		SLATE_ARGUMENT(FString, Under)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	bool IsOver() const { return Age > 5.f; }

private:
	float Strength() const;
	/** Counted only while it is really on screen, so a pause to load does not use it up. */
	float Age = 0.f;
};
