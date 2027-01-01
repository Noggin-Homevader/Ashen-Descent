#pragma once

#include "CoreMinimal.h"
#include "AshenData.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class UAshenGame;
class UTexture2D;
struct FAshenItem;

/** The chapters of the book that are built, in the web game's order. */
enum class EAshenChapter : uint8
{
	Character,
	Satchel,
	Skills,
	Contracts,
	Bestiary,
};

/** The web game's Folio: a two-page book with the contents on the left and the open chapter on the right. */
class SAshenFolio : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenFolio) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		SLATE_ARGUMENT(EAshenChapter, Chapter)
		/** What the hero is seen in, on the character page. */
		SLATE_ARGUMENT(class AAshenMirror*, Mirror)
		/** Legendary pieces can only be salvaged in town. */
		SLATE_ARGUMENT(bool, InTown)
		SLATE_EVENT(FSimpleDelegate, OnClose)
		/** Something worn changed. */
		SLATE_EVENT(FSimpleDelegate, OnChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	void Rebuild();
	TSharedRef<SWidget> Contents();
	/** The cover, which swings open when the book is taken up. */
	TSharedRef<SWidget> FrontCover();
	TSharedRef<SWidget> Spine();
	/** To the chapter before or after. */
	void StepChapter(int32 By);
	/** The leaf last shown, to be turned. */
	TSharedPtr<SWidget> LastLeaf;
	int32 LastChapter = -1;
	bool bOpening = true;
	TSharedRef<SWidget> CharacterPage();
	/** The Last Ember, lit or burnt out. */
	TSharedRef<SWidget> EmberSlot();
	TSharedRef<SWidget> SatchelPage();
	TSharedRef<SWidget> SkillsPage();
	TSharedRef<SWidget> ContractsPage();
	TSharedRef<SWidget> BestiaryPage();
	TSharedRef<SWidget> SuppliesList();
	TSharedRef<SWidget> TradesList();

	TSharedRef<SWidget> GearSlot(const FString& Label, const FAshenItem* Item, int32 WornIndex);
	TSharedRef<SWidget> ItemCard(const FAshenItem& Item, bool bCompare);
	TSharedRef<SWidget> Popup();
	TSharedRef<SWidget> GearGrid();
	TSharedRef<SWidget> SalvageBar();
	TSharedRef<SWidget> StockList();
	TSharedRef<SWidget> SkillCard();
	/** The ten keys: click one to choose what goes there, or drag skills onto and about them. */
	TSharedRef<SWidget> KeysRow();
	const FSlateBrush* Icon(const FString& Asset);
	/** A plain labelled button. */
	TSharedRef<SWidget> Choice(const FString& Label, bool bLit, TFunction<void()> Action);
	/** Says something at the foot of the page. */
	void Note(const FString& What) { Notice = What; }

	/** A button with no look of its own round whatever it holds. */
	TSharedRef<SWidget> Press(TSharedRef<SWidget> Inside, TFunction<void()> Action, TSharedPtr<class IToolTip> Tip = nullptr);
	TSharedRef<SWidget> Words(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false, float Wrap = 0.f);
	TSharedRef<SWidget> Picture(const FString& Asset, float Side, float Bright = 1.f);
	TSharedRef<SWidget> Plate(TSharedRef<SWidget> Inside, const FLinearColor& Fill, const FLinearColor& Edge, float Radius = 8.f,
		FMargin Padding = FMargin(8.f), float Border = 1.5f);
	const FSlateBrush* Box(const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float Border);

	TWeakObjectPtr<UAshenGame> Game;
	TWeakObjectPtr<class AAshenMirror> Mirror;
	FName PickedRace;
	EAshenChapter Chapter = EAshenChapter::Satchel;
	bool bInTown = false;
	FSimpleDelegate OnClose;
	FSimpleDelegate OnChanged;

	TSharedPtr<SBox> Root;
	/** The item whose card is open: in the bag, or worn. */
	int32 PickedBag = INDEX_NONE;
	int32 PickedWorn = INDEX_NONE;
	/** Discarding takes a second click. */
	bool bDiscarding = false;
	/** Gear, materials or crafting stock. */
	/** The bag's open tab, kept from one opening to the next. */
	int32& BagTab = LastTab();
public:
	static int32& LastTab() { static int32 Kept = 0; return Kept; }
private:
	/** Ticking pieces to salvage. */
	bool bSelecting = false;
	TSet<int32> Ticked;
	FString Notice;
	/** The skill shown beside the tree. */
	FName PickedSkill;
	/** The key being given a skill. */
	int32 PickingKey = INDEX_NONE;

	TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	TArray<TStrongObjectPtr<UTexture2D>> Textures;
};
