#pragma once

#include "CoreMinimal.h"
#include "AshenSave.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SVerticalBox;
class SHorizontalBox;
class SWrapBox;
class UTexture2D;

/** The page number that stands for the window of whichever shop the hero is in. */
constexpr int32 AshenTradePage = 100;
/** And the one for the War Table by the gate. */
constexpr int32 AshenWarPage = 101;

DECLARE_DELEGATE_TwoParams(FAshenGoRaid, FName /*Raid*/, int32 /*Tier, or nothing to scout*/);

/**
 * A shop's own window, as Ashen Descent lays it out. At the counter the keeper talks to you first; each trade is then a ledger
 * docked beside the room: the wares in rows on the left, the counter and your bag on the right. The workbench is a blueprint table.
 */
class SAshenTrade : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenTrade) {}
		SLATE_ARGUMENT(UAshenGame*, Game)
		SLATE_ARGUMENT(FName, Shop)
		SLATE_ARGUMENT(FString, Keeper)
		SLATE_ARGUMENT(FString, Title)
		SLATE_ARGUMENT(FString, Quote)
		/** The tab to open at. None: the keeper is spoken to first. */
		SLATE_ARGUMENT(FString, Open)
		SLATE_EVENT(FAshenGoRaid, OnRaid)
		SLATE_EVENT(FSimpleDelegate, OnClose)
		SLATE_EVENT(FSimpleDelegate, OnChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** For testing: presses something as the hand would. "say 2", "pick <name>", "do", "more 0", "tab <name>", "kind <name>", "find <words>". */
	static FString Poke(const FString& What);
	static FString IconOf(const FAshenItem& Item);

private:
	static TWeakPtr<SAshenTrade> Open_;
	/** One ware in the ledger. */
	struct FLine
	{
		FString Key, Icon, Name, Under, Mid, Price, Tip, Verb, Kind;
		FLinearColor Colour = FLinearColor::White;
		bool bCan = false, bLit = false, bDirect = false, bShut = false, bTick = false;
		TFunction<void()> Do;
		/** Other things to do with it, on the counter; and small buttons in the row itself. */
		TArray<TPair<FString, TFunction<void()>>> More, Quick;
		/** A piece of gear shows its numbers on the counter. */
		TSharedPtr<FAshenItem> Item;
		TFunction<TSharedRef<SWidget>()> Card;
		int32 Worth = 0, Level = 0;
		/** Its place in the bag, for what can be ticked. */
		int32 Index = INDEX_NONE;
	};
	struct FLedger { TSharedPtr<SVerticalBox> Box; TArray<FLine> Lines; };

	void Rebuild();
	/** Does something, says what came of it, and draws the page again. */
	void Do(TFunction<FString()> Action, bool bWorn = false);

	// The window itself: AshenLedger.cpp
	void Talk();
	void Tell(const FString& Said);
	void Choose(int32 Option);
	void Go(int32 InTab);
	void Shelve();
	void Fill();
	TSharedRef<SWidget> Row(const FLine& Line_);
	TSharedRef<SWidget> Counter();
	TSharedRef<SWidget> Purse();
	TSharedRef<SWidget> Frame(TSharedRef<SWidget> Inside, const FLinearColor& Glow);
	TSharedRef<SWidget> Header(const FLinearColor& Glow, bool bShort);
	TSharedRef<SWidget> Pill(const FString& Text, const FLinearColor& Colour);
	TSharedRef<SWidget> Coin(const FString& Text, int32 Size, const FLinearColor& Colour);
	TSharedRef<SWidget> Facts(const FAshenItem& Item);
	/** The keeper has something to say about what was just done. */
	void React(const TCHAR* Kind);
	static FString Role(FName Shop);
	static FString SignFor(const FString& Tab);

	/** Starts a new list; what follows goes into it. */
	void Ledger();
	/** Adds a ware to the list. */
	FLine& Ware(const FString& Icon, const FString& Name, const FLinearColor& Colour, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, const FString& Tip = FString(), bool bLit = false);
	FLine& Piece(const FAshenItem& Item, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, bool bLit = false);

	void War();
	void Craft();
	void Enhance();
	void Dragon();
	void Repairs();
	void Tools();
	void Wares();
	void Selling();
	void Salvaging();
	void Potions();
	void Alchemy();
	void Boxes();
	void Bones();
	void Board();
	void Quests();
	void Rank();
	void Store();
	void Armoury();
	void Bounties();
	void Table();
	void Crystals();
	void Enchanting();
	void Scabbards();
	void Companion();
	void Food();
	void PetGear();
	void Training();
	void Rekindling();
	void GraftPage();
	void Pouches();
	void Professions();
	void Refining();
	void Cooking();
	void Fishmonger();
	void Stall();
	void Stores();
	void Recipes();
	void Fortune();
	void RankBar();

	TSharedRef<SWidget> Words(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false, float Wrap = 0.f);
	TSharedRef<SWidget> Picture(const FString& Asset, float Side, const FLinearColor& Tint = FLinearColor::White);
	const FSlateBrush* Seen(const FString& Asset);
	bool Has(const FString& Asset);
	TSharedRef<SWidget> Plate(TSharedRef<SWidget> Inside, const FLinearColor& Fill, const FLinearColor& Edge, float Radius = 8.f, FMargin Padding = FMargin(8.f), float Border = 1.5f);
	const FSlateBrush* Box(const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float Border);
	TSharedRef<SWidget> Press(TSharedRef<SWidget> Inside, TFunction<void()> Action);
	TSharedRef<SWidget> Button(const FString& Label, bool bLit, TFunction<void()> Action);
	/** A broad button across the whole width. */
	TSharedRef<SWidget> Broad(const FString& Label, bool bLit, TFunction<void()> Action, int32 Size = 13);
	TSharedRef<SWidget> Tile(const FString& Icon, const FString& Name, const FLinearColor& Colour, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, const FString& Tip = FString(), bool bLit = false);
	TSharedRef<SWidget> ItemTile(const FAshenItem& Item, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, bool bLit = false);
	void Head(const FString& Text, const FString& Small = FString());
	void Say(const FString& Text);
	SWrapBox& Grid();
	/** One small lozenge: a material with its picture, a gem, an element. */
	TSharedRef<SWidget> Chip(const FString& Text, const FLinearColor& Colour, bool bLit, bool bHave, TFunction<void()> Action, const FString& Tip = FString());
	/** The same with only its picture and how many there are, as on the workbench. */
	TSharedRef<SWidget> Stuff(const FAshenMaterial& Material, bool bLit, bool bHave, TFunction<void()> Action, const FString& Tip);
	/** Where the picture of a material, monster part, potion or the like is kept. */
	static FString IconOf(FName Key);

	TWeakObjectPtr<UAshenGame> Game;
	FName Shop;
	FString Keeper, Title, Quote, Notice;
	FSimpleDelegate OnClose, OnChanged;
	FAshenGoRaid OnRaid;
	TArray<TPair<FString, void (SAshenTrade::*)()>> Tabs;
	int32 Tab = 0;
	/** Opened from a bench: only that bench's page is shown. */
	bool bBench = false;
	static FString BenchOf(const FString& Bench);
	TSharedPtr<SBox> Root;
	TSharedPtr<SVerticalBox> Body;

	/** Talking to the keeper. */
	bool bTalking = false;
	FString Spoken;
	double SpokenAt = 0.0;
	TArray<TPair<FString, TFunction<void()>>> Options;

	TArray<FLedger> Lists;
	FString Verb;
	FString ColumnMid, ColumnPrice;
	FString Selected, Search, Kind = TEXT("All");
	int32 Order = 0;
	TSharedPtr<SBox> CounterBox;
	TSharedPtr<class SEditableText> SearchBox;
	TSharedPtr<class SScrollBox> Rolling;
	float RolledTo = 0.f;
	const FLine* Hovered = nullptr;
	/** What a page adds to the foot of the counter. */
	TFunction<TSharedRef<SWidget>()> CounterFoot;
	TSharedPtr<SBox> ToolBox;

	int32 Picked = INDEX_NONE;
	bool bPickedWorn = false;
	FName Element, Gem, Crystal;
	FName SheathBody, SheathTrim;
	int32 SheathDesign = INDEX_NONE;
	FName DragonSlot = TEXT("Armor");
	int32 DragonDesign = 0;
	/** On the workbench: the patterns not yet known are shown too, and the piece just made. */
	bool bAllPatterns = false;
	TSharedPtr<FAshenItem> Made;
	/** What is laid on the wheel or the scales, by its place in the bag. */
	TSet<int32> Laid;
	/** Buttons to lay a whole rarity down at once. True where there is something to choose from. */
	void Lay();
	int32 Foretold = 0;

	TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
	TArray<TStrongObjectPtr<UTexture2D>> Textures;
};
