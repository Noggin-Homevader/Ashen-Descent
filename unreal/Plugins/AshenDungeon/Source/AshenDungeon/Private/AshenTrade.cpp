#include "AshenTrade.h"
#include "AshenTown.h"
#include "AshenZone.h"
#include "AshenGuardian.h"

#include "AshenRaid.h"
#include "AshenSave.h"
#include "Algo/Find.h"
#include "AshenStyle.h"
#include "AshenTradeLook.h"
#include "AshenVoice.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SToolTip.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** The trade's own colours: soot and ember for the smith, green glass for the apothecary, and so on. */
	void Trade(FName Shop, FLinearColor& Cover, FLinearColor& Glow)
	{
		struct FLook { const TCHAR* Shop; const TCHAR* Cover; const TCHAR* Glow; };
		static const FLook Looks[] = { { TEXT("smi"), TEXT("3C1D10"), TEXT("FF7A2A") }, { TEXT("arm"), TEXT("4A1A1A"), TEXT("D4A017") }, { TEXT("sup"), TEXT("143A30"), TEXT("5FD49A") },
			{ TEXT("tra"), TEXT("3E2C16"), TEXT("C8A064") }, { TEXT("gam"), TEXT("3A0E1C"), TEXT("E0344A") }, { TEXT("gld"), TEXT("3A2A18"), TEXT("E8B84A") }, { TEXT("tav"), TEXT("4A2A1A"), TEXT("FFB45A") },
			{ TEXT("arc"), TEXT("241A44"), TEXT("B48AFF") }, { TEXT("kennel"), TEXT("2A3E1E"), TEXT("8BD17C") }, { TEXT("charnel"), TEXT("1E2A20"), TEXT("7AFF9A") }, { TEXT("war"), TEXT("2E2A20"), TEXT("FFB24A") } };
		Cover = Hex(TEXT("4A1D12"));
		Glow = Gold;
		for (const FLook& Each : Looks)
		{
			if (Shop == Each.Shop)
			{
				Cover = Hex(Each.Cover);
				Glow = Hex(Each.Glow);
			}
		}
	}
}

void SAshenTrade::Construct(const FArguments& Args)
{
	Open_ = StaticCastSharedRef<SAshenTrade>(AsShared());
	Game = Args._Game;
	Shop = Args._Shop;
	Keeper = Args._Keeper;
	Title = Args._Title;
	Quote = Args._Quote;
	OnRaid = Args._OnRaid;
	OnClose = Args._OnClose;
	OnChanged = Args._OnChanged;
	const FString Id = Shop.ToString();
	auto Add = [this](const TCHAR* Name, void (SAshenTrade::*Draw)()) { Tabs.Emplace(Name, Draw); };
	if (Id == TEXT("war"))
	{
		for (const FAshenRaidDef& Each : FAshenRaidDef::All())
		{
			Add(Each.Name, &SAshenTrade::War);
		}
	}
	else if (Id == TEXT("smi")) { Add(TEXT("Workbench"), &SAshenTrade::Craft); Add(TEXT("Enhance"), &SAshenTrade::Enhance); Add(TEXT("Repair"), &SAshenTrade::Repairs); Add(TEXT("Gathering tools"), &SAshenTrade::Tools); Add(TEXT("Dragonforge"), &SAshenTrade::Dragon); Add(TEXT("Smelting"), &SAshenTrade::Refining); Add(TEXT("Recipe Book"), &SAshenTrade::Recipes); Add(TEXT("Salvage"), &SAshenTrade::Salvaging); Add(TEXT("Materials"), &SAshenTrade::Stores); }
	else if (Id == TEXT("craft")) { Add(TEXT("Professions"), &SAshenTrade::Professions); Add(TEXT("Sawmill"), &SAshenTrade::Refining); Add(TEXT("Smelting"), &SAshenTrade::Refining); Add(TEXT("Herb bench"), &SAshenTrade::Refining); Add(TEXT("Fishmonger"), &SAshenTrade::Fishmonger); Add(TEXT("Cooking"), &SAshenTrade::Cooking); }
	else if (Id.StartsWith(TEXT("stall_"))) { Add(Id == TEXT("stall_bread") ? TEXT("The baker") : Id == TEXT("stall_cheese") ? TEXT("The cheesemonger") : Id == TEXT("stall_fruit") ? TEXT("The fruit seller") : TEXT("The spice trader"), &SAshenTrade::Stall); }
	else if (Id == TEXT("arm")) { Add(TEXT("Arms and armour"), &SAshenTrade::Wares); Add(TEXT("Sell"), &SAshenTrade::Selling); }
	else if (Id == TEXT("sup")) { Add(TEXT("Potions and tonics"), &SAshenTrade::Potions); Add(TEXT("The cauldron"), &SAshenTrade::Alchemy); if (UAshenGame::EmberTown(AAshenTown::Standing())) { Add(TEXT("Rekindling"), &SAshenTrade::Rekindling); } }
	else if (Id == TEXT("gam")) { Add(TEXT("Strongboxes"), &SAshenTrade::Boxes); Add(TEXT("Bone dice"), &SAshenTrade::Bones); Add(TEXT("Fortune"), &SAshenTrade::Fortune); }
	else if (Id == TEXT("gld")) { Add(TEXT("Quest Board"), &SAshenTrade::Board); Add(TEXT("Your quests"), &SAshenTrade::Quests); Add(TEXT("Rank"), &SAshenTrade::Rank); Add(TEXT("Guild Shop"), &SAshenTrade::Armoury); Add(TEXT("Guild Store"), &SAshenTrade::Store); Add(TEXT("Bounties"), &SAshenTrade::Bounties); }
	else if (Id == TEXT("tav")) { Add(TEXT("The table"), &SAshenTrade::Table); Add(TEXT("Cooking"), &SAshenTrade::Cooking); }
	else if (Id == TEXT("arc")) { Add(TEXT("Crystals"), &SAshenTrade::Crystals); Add(TEXT("Enchanting"), &SAshenTrade::Enchanting); Add(TEXT("Scabbards"), &SAshenTrade::Scabbards); }
	else if (Id == TEXT("kennel")) { Add(TEXT("Companions"), &SAshenTrade::Companion); Add(TEXT("Training"), &SAshenTrade::Training); Add(TEXT("Food"), &SAshenTrade::Food); Add(TEXT("Barding and collars"), &SAshenTrade::PetGear); }
	else if (Id == TEXT("charnel")) { Add(TEXT("Grafts"), &SAshenTrade::GraftPage); Add(TEXT("Barding and collars"), &SAshenTrade::PetGear); }
	else { Add(TEXT("Sell"), &SAshenTrade::Selling); Add(TEXT("Salvage"), &SAshenTrade::Salvaging); Add(TEXT("Pouches and scrolls"), &SAshenTrade::Pouches); }

	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		if (Tabs[Index].Key == Args._Open)
		{
			Tab = Index;
			bBench = Tabs.Num() > 1;
		}
	}
	ChildSlot[SAssignNew(Root, SBox)];
	// At the counter they speak first; at a bench you are already at work.
	if (Args._Open.IsEmpty() && !Keeper.IsEmpty() && Shop != TEXT("war") && Shop != TEXT("craft") && !Shop.ToString().StartsWith(TEXT("stall_")))
	{
		Talk();
	}
	else
	{
		Rebuild();
	}
}

FReply SAshenTrade::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// Letters typed into the search are only letters.
	if (SearchBox.IsValid() && SearchBox->HasKeyboardFocus())
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	if (Key == EKeys::F || Key == EKeys::I || Key == EKeys::R || Key == EKeys::Tab || Key == EKeys::Q)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Numbers); ++Index)
	{
		if (Key == Numbers[Index])
		{
			if (bTalking)
			{
				Choose(Index);
			}
			else if (!bBench && Index < Tabs.Num())
			{
				Tab = Index;
				Rebuild();
			}
			return FReply::Handled();
		}
	}
	return FReply::Unhandled();
}

const FSlateBrush* SAshenTrade::Box(const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float Border)
{
	TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(FString::Printf(TEXT("%s|%s|%.1f|%.1f"), *Fill.ToString(), *Edge.ToString(), Radius, Border));
	if (!Brush.IsValid())
	{
		Brush = MakeShared<FSlateRoundedBoxBrush>(Fill, Radius, Edge, Border);
	}
	return Brush.Get();
}

TSharedRef<SWidget> SAshenTrade::Plate(TSharedRef<SWidget> Inside, const FLinearColor& Fill, const FLinearColor& Edge, float Radius, FMargin Padding, float Border)
{
	return SNew(SBorder).BorderImage(Box(Fill, Edge, Radius, Border)).Padding(Padding)[Inside];
}

TSharedRef<SWidget> SAshenTrade::Words(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold, float Wrap)
{
	return SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(Text, bBold, Size)).ColorAndOpacity(Color).WrapTextAt(Wrap);
}

const FSlateBrush* SAshenTrade::Seen(const FString& Asset)
{
	TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(Asset);
	if (!Brush.IsValid())
	{
		Brush = MakeShared<FSlateBrush>();
		Brush->ImageSize = FVector2D(64.0, 64.0);
		Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
		FString Folder, Name = Asset;
		Asset.Split(TEXT("/"), &Folder, &Name, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		if (UTexture2D* Texture = Asset.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), *Asset, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Textures.Emplace(Texture);
			Brush->SetResourceObject(Texture);
			Brush->DrawAs = ESlateBrushDrawType::Image;
		}
	}
	return Brush.Get();
}

bool SAshenTrade::Has(const FString& Asset)
{
	return !Asset.IsEmpty() && Seen(Asset)->DrawAs != ESlateBrushDrawType::NoDrawType;
}

TSharedRef<SWidget> SAshenTrade::Picture(const FString& Asset, float Side, const FLinearColor& Tint)
{
	return SNew(SBox).WidthOverride(Side).HeightOverride(Side)[SNew(SImage).Image(Seen(Asset)).ColorAndOpacity(Tint)];
}

TSharedRef<SWidget> SAshenTrade::Press(TSharedRef<SWidget> Inside, TFunction<void()> Action)
{
	return SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(FMargin(0.f))
		.IsFocusable(false)
		.Cursor(EMouseCursor::Hand)
		.OnClicked_Lambda([Action] { Action(); return FReply::Handled(); })
		[
			Inside
		];
}

TSharedRef<SWidget> SAshenTrade::Button(const FString& Label, bool bLit, TFunction<void()> Action)
{
	return Press(Plate(Words(Label, 11, bLit ? Hex(TEXT("FFF4E0")) : Hex(TEXT("EAD8B0")), true), bLit ? Ember : Hex(TEXT("2C1E13")), bLit ? Hex(TEXT("FFB06A")) : Hex(TEXT("8A6A30"), .7f), 6.f, FMargin(13.f, 6.f), 1.f), Action);
}

TSharedRef<SWidget> SAshenTrade::Broad(const FString& Label, bool bLit, TFunction<void()> Action, int32 Size)
{
	return Press(Plate(SNew(SBox).HAlign(HAlign_Center).MinDesiredHeight(22.f).VAlign(VAlign_Center)[Words(Label, Size, bLit ? Hex(TEXT("FFF4E0")) : Hex(TEXT("EAD8B0")), true)], bLit ? Ember : Hex(TEXT("241910")), bLit ? Hex(TEXT("FFB06A")) : Hex(TEXT("8A6A30"), .7f), 6.f, FMargin(6.f, 5.f), 1.f), Action);
}

TSharedRef<SWidget> SAshenTrade::Chip(const FString& Text, const FLinearColor& Colour, bool bLit, bool bHave, TFunction<void()> Action, const FString& Tip)
{
	// A material goes by its picture; the longest name that fits is the right one.
	const FAshenMaterial* Of = nullptr;
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		if (Text.StartsWith(Each.Name) && (!Of || FCString::Strlen(Each.Name) > FCString::Strlen(Of->Name)))
		{
			Of = &Each;
		}
	}
	const float Fade = bHave ? 1.f : .4f;
	TSharedRef<SWidget> Mark = Of && Has(IconOf(FName(Of->Key))) ? Picture(IconOf(FName(Of->Key)), 22.f, FLinearColor(Fade, Fade, Fade))
		: StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(12.f).HeightOverride(12.f)[SNew(SImage).Image(Box(Colour * Fade, FLinearColor::Transparent, 6.f, 0.f))]);
	TSharedRef<SWidget> Made_ = Press(
		Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)[Mark]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Text, 10, bHave ? Plain : Dim * 0.8f, bLit)],
			bLit ? Hex(TEXT("5A2A10")) : Hex(TEXT("1C130C")), bLit ? Hex(TEXT("FF9A4A")) : Line, 6.f, FMargin(8.f, 4.f), bLit ? 2.f : 1.f), Action);
	if (!Tip.IsEmpty())
	{
		Made_->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Gilt, 8.f, 1.f))[Words(Tip, 11, Plain, false, 320.f)]);
	}
	return Made_;
}

TSharedRef<SWidget> SAshenTrade::Stuff(const FAshenMaterial& Material, bool bLit, bool bHave, TFunction<void()> Action, const FString& Tip)
{
	const FString Icon = IconOf(FName(Material.Key));
	const float Fade = bHave ? 1.f : .35f;
	TSharedRef<SWidget> Made_ = Press(Plate(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Has(Icon) ? Picture(Icon, 19.f, FLinearColor(Fade, Fade, Fade)) : StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(14.f).HeightOverride(14.f)[SNew(SImage).Image(Box(Hex(Material.Colour) * Fade, FLinearColor::Transparent, 7.f, 0.f))])]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)[Words(FString::FromInt(Game->Have(Material.Key)), 9, bHave ? Plain : Dim * .7f, true)],
		bLit ? Hex(TEXT("5A2A10")) : Hex(TEXT("20160E")), bLit ? Hex(TEXT("FFC070")) : Line, 5.f, FMargin(5.f, 2.f), bLit ? 2.f : 1.f), Action);
	Made_->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Gilt, 8.f, 1.f))[Words(Tip, 11, Plain, false, 320.f)]);
	return Made_;
}

FString SAshenTrade::IconOf(const FAshenItem& Item)
{
	auto File = [](const FString& Name)
	{
		FString Key;
		for (const TCHAR Letter : Name)
		{
			if (FChar::IsAlnum(Letter))
			{
				Key.AppendChar(Letter);
			}
		}
		return TEXT("Items/") + Key;
	};
	if (!Item.Relic.IsNone() && !Item.Relic.ToString().StartsWith(TEXT("R_")))
	{
		return TEXT("Raids/") + Item.Relic.ToString();
	}
	// A legendary has a picture of its own; the rest go by their shape.
	const FString Own = File(Item.Name);
	const FString Name = Own.Mid(6);
	return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), *Own, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet) ? Own : File(Item.Base);
}

TSharedRef<SWidget> SAshenTrade::Tile(const FString& Icon, const FString& Name, const FLinearColor& Colour, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action,
	const FString& Tip, bool bLit)
{
	TSharedRef<SVerticalBox> Inside = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, Icon.IsEmpty() ? 0.f : 8.f, 0.f)
			[
				Icon.IsEmpty() ? StaticCastSharedRef<SWidget>(SNew(SSpacer)) : Picture(Icon, 46.f)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(Name, 11, Colour, true, Icon.IsEmpty() ? 215.f : 165.f)]
				+ SVerticalBox::Slot().AutoHeight()[Words(Under, 9, Dim, false, Icon.IsEmpty() ? 215.f : 165.f)]
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SSpacer)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Words(Price, 11, bCan ? Gold : Bad, true)];
	TSharedRef<SWidget> Made_ = Press(SNew(SBox).WidthOverride(244.f).MinDesiredHeight(84.f)
		[
			Plate(Inside, bLit ? Hex(TEXT("4A2E12")) : Well, bLit ? Gold : Colour * 0.7f, 9.f, FMargin(9.f, 7.f), bLit ? 3.f : 1.5f)
		], Action);
	if (!Tip.IsEmpty())
	{
		Made_->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Gold, 8.f, 1.5f))[Words(Tip, 11, Plain, false, 340.f)]);
	}
	return Made_;
}

TSharedRef<SWidget> SAshenTrade::ItemTile(const FAshenItem& Item, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, bool bLit)
{
	FString Tip = FString::Printf(TEXT("%s\n%s %s   item level %d\n%s\n%s"), *Item.Name, RarityNames[FMath::Clamp(Item.Rarity, 0, 3)], *Item.SlotName(), Item.Level, *UAshenGame::Numbers(Item), *Item.WhoCanUse());
	if (Item.CrystalGrade > 0)
	{
		Tip += FString::Printf(TEXT("\n%s Crystal, grade %d"), *Item.Crystal.ToString(), Item.CrystalGrade);
	}
	if (!Item.Set.IsNone() && Game.IsValid())
	{
		Tip += TEXT("\n") + FString::Join(Game->SetLines(Item.Set), TEXT("\n"));
	}
	Tip += FString::Printf(TEXT("\nDurability %.0f / %.0f"), FMath::Max(Item.Durability() - Item.Worn, 0.f), Item.Durability());
	return Tile(IconOf(Item), Item.Name, RarityColor(Item.Rarity), Under, Price, bCan, Action, Tip, bLit);
}

void SAshenTrade::War()
{
	const FAshenRaidDef& Raid = FAshenRaidDef::All()[FMath::Clamp(Tab, 0, FAshenRaidDef::All().Num() - 1)];
	const FName Key(Raid.Key);
	const FLinearColor Colour = Hex(Raid.Colour);
	const bool bOpen = Game->RaidOpen(Key);
	const int32 Marks = Game->Hero().RaidMarks.FindRef(Key), Wins = Game->Hero().RaidWins.FindRef(Key);
	TSharedRef<SVerticalBox> Told = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(Raid.Name, 26, Colour, true)]
		+ SVerticalBox::Slot().AutoHeight()[Words(FString(Raid.Title) + TEXT("   -   ") + Raid.Where + FString::Printf(TEXT(", floor %d"), Game->RaidFloor(Key)), 12, Gold)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)[Words(Raid.Tale, 11, Plain, false, 640.f)];
	for (const TPair<const TCHAR*, const TCHAR*>& Each : Raid.Expect)
	{
		Told->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(170.f)[Words(Each.Key, 11, Colour, true)]]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Each.Value, 11, Dim, false, 460.f)]
		];
	}
	Body->AddSlot().AutoHeight().Padding(0.f, 6.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 16.f, 0.f)[Plate(Picture(FString(TEXT("Raids/")) + Raid.Key, 290.f), Well, Colour * 0.7f, 10.f, FMargin(6.f), 2.f)]
		+ SHorizontalBox::Slot().FillWidth(1.f)[Told]
	];
	if (bOpen)
	{
		// Its three faces, side by side: each opens with a victory over the last.
		const int32 Won = Game->RaidTierWon(Key);
		TSharedRef<SHorizontalBox> Faces = SNew(SHorizontalBox);
		for (int32 Tier = 1; Tier <= 3; ++Tier)
		{
			const FAshenRaidTier& Face = FAshenRaidTier::Of(Key, Tier);
			const bool bMay = Won >= Tier - 1;
			const FLinearColor Hue = Hex(Face.Colour);
			TSharedRef<SVerticalBox> Card = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(FString(FAshenRaidTier::Rank(Tier)) + (Won >= Tier ? TEXT("   won") : TEXT("")), 10, Won >= Tier ? Gold : Dim)]
				+ SVerticalBox::Slot().AutoHeight()[Words(Face.Title, 15, bMay ? Hue : Dim, true, 290.f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)[Words(FString(Face.Element) + (Tier == 1 ? TEXT("") : Tier == 2 ? TEXT(", harder") : TEXT(", hardest")) + FString::Printf(TEXT(".  %d %s%s"), Tier, Raid.Mark, Tier > 1 ? TEXT("s") : TEXT("")), 10, Gold, false, 290.f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[Words(Face.Tale, 10, Plain, false, 290.f)];
			if (Face.Law != EAshenLaw::None)
			{
				Card->AddSlot().AutoHeight().Padding(0.f, 3.f)[Words(Face.LawName, 11, Hue, true, 290.f)];
				Card->AddSlot().AutoHeight()[Words(Face.LawTip, 10, Plain, false, 290.f)];
			}
			for (const TPair<const TCHAR*, const TCHAR*>& Each : Face.Expect)
			{
				Card->AddSlot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)[Words(Each.Key, 10, Hue, true, 290.f)];
				Card->AddSlot().AutoHeight()[Words(Each.Value, 9, Dim, false, 290.f)];
			}
			Card->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
			Card->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Button(bMay ? TEXT("Fight") : FString::Printf(TEXT("Win the %s"), *FString(FAshenRaidTier::Rank(Tier - 1)).ToLower()), bMay, [this, Key, Tier] { OnClose.ExecuteIfBound(); OnRaid.ExecuteIfBound(Key, Tier); })];
			Faces->AddSlot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)[Plate(SNew(SBox).WidthOverride(300.f)[Card], Well, bMay ? Hue * 0.8f : Dim * 0.5f, 9.f, FMargin(11.f), 2.f)];
		}
		Head(TEXT("Three faces"), TEXT("Not one fight made harder, but three fights: another element, another law on the field, other moves. Falling costs nothing but the attempt."));
		Body->AddSlot().AutoHeight().Padding(0.f, 4.f)[Faces];
		Body->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)[Button(TEXT("Scout it first"), true, [this, Key] { OnClose.ExecuteIfBound(); OnRaid.ExecuteIfBound(Key, 0); })]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(TEXT("Scouting is a gentler fight with the first face, to learn it by. It pays ordinary spoils and no relics."), 10, Dim, false, 620.f)]
		];
	}
	else
	{
		Say(FString::Printf(TEXT("Closed. Go deeper than floor %d in the dungeon and the way will be found."), Raid.Home));
	}
	Head(TEXT("Relics"), FString::Printf(TEXT("Only from %s. Victories: %d.   %ss: %d of the %d a relic costs."), Raid.Name, Wins, Raid.Mark, Marks, UAshenGame::RelicPrice));
	SWrapBox& Shelf = Grid();
	for (const FAshenRelic& Each : UAshenGame::RelicsOf(Key))
	{
		const FAshenItem Item = Game->MakeRelic(Each.Id, Game->RaidFloor(Key));
		const FName Id = Each.Id;
		const bool bCan = Marks >= UAshenGame::RelicPrice;
		Shelf.AddSlot()[ItemTile(Item, Item.Base, bCan ? FString::Printf(TEXT("Take for %d"), UAshenGame::RelicPrice) : FString(), bCan, [this, Key, Id] { Do([this, Key, Id] { return Game->BuyRelic(Key, Id); }); })];
	}
}

void SAshenTrade::Head(const FString& Text, const FString& Small)
{
	Body->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 6.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[Words(TEXT("◆"), 8, Gilt)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Text, 14, Gold, true)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 2.f, 8.f, 0.f)[Words(Small, 9, Dim, false, 560.f)]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SNew(SBox).HeightOverride(1.f)[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Fade"))).ColorAndOpacity(Gilt.CopyWithNewOpacity(.5f))]]
	];
}

void SAshenTrade::Say(const FString& Text)
{
	Body->AddSlot().AutoHeight().Padding(0.f, 1.f, 0.f, 7.f)[SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(Text, false, 10)).ColorAndOpacity(Hex(TEXT("CDBB9A"))).AutoWrapText(true)];
}

SWrapBox& SAshenTrade::Grid()
{
	TSharedRef<SWrapBox> Made_ = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6.0, 6.0));
	Body->AddSlot().AutoHeight()[Made_];
	return *Made_;
}

void SAshenTrade::Do(TFunction<FString()> Action, bool bWorn)
{
	const int32 Before = Game.IsValid() ? Game->Hero().Gold : 0;
	const FString Said = Action();
	if (Game.IsValid())
	{
		const int32 Now = Game->Hero().Gold;
		AshenVoice::Play(Game.Get(), Now != Before ? TEXT("coin") : TEXT("ui"));
		if (Now != Before)
		{
			React(Now > Before ? TEXT("sell") : TEXT("buy"));
		}
	}
	Notice = Said.IsEmpty() ? Notice : Said;
	if (bWorn)
	{
		OnChanged.ExecuteIfBound();
	}
	Rebuild();
}

FString SAshenTrade::BenchOf(const FString& Bench)
{
	static const TMap<FString, const TCHAR*> Benches = { { TEXT("Workbench"), TEXT("at the crafting bench") }, { TEXT("Enhance"), TEXT("at the anvil") }, { TEXT("Repair"), TEXT("at the grindstone") }, { TEXT("Gathering tools"), TEXT("at the tool bench") }, { TEXT("Dragonforge"), TEXT("at the Dragonforge") }, { TEXT("Smelting"), TEXT("at the furnace") }, { TEXT("Salvage"), TEXT("at the breaking wheel") }, { TEXT("Materials"), TEXT("in the material stores") },
		{ TEXT("Sell"), TEXT("on the scales") }, { TEXT("Pouches and scrolls"), TEXT("at the tailor's table") }, { TEXT("The cauldron"), TEXT("at the cauldron") }, { TEXT("Quest Board"), TEXT("on the board") }, { TEXT("Your quests"), TEXT("at the ledger desk") }, { TEXT("Bounties"), TEXT("on the bounty board") }, { TEXT("Guild Store"), TEXT("at the store stall") },
		{ TEXT("Crystals"), TEXT("at the crystal altar") }, { TEXT("Enchanting"), TEXT("at the enchanting altar") }, { TEXT("Scabbards"), TEXT("at the sheath bench") }, { TEXT("Grafts"), TEXT("at the slab") }, { TEXT("Bone dice"), TEXT("at the dice table") }, { TEXT("Fortune"), TEXT("in the glass") }, { TEXT("Recipe Book"), TEXT("on the lectern") }, { TEXT("Strongboxes"), TEXT("by the chests") }, { TEXT("Cooking"), TEXT("at the fire") }, { TEXT("Sawmill"), TEXT("at the saw") }, { TEXT("Herb bench"), TEXT("among the drying herbs") }, { TEXT("Fishmonger"), TEXT("at the fish stall") }, { TEXT("Professions"), TEXT("on the artisans' board") } };
	const TCHAR* const* Found = Benches.Find(Bench);
	return Found ? *Found : TEXT("");
}

void SAshenTrade::Rebuild()
{
	if (!Game.IsValid())
	{
		return;
	}
	FLinearColor Cover, Glow;
	Trade(Shop, Cover, Glow);
	Tab = FMath::Clamp(Tab, 0, Tabs.Num() - 1);
	const FString Here = Tabs[Tab].Key;
	const bool bWar = Shop == TEXT("war"), bForge = Here == TEXT("Workbench");
	if (Rolling.IsValid())
	{
		RolledTo = Rolling->GetScrollOffset();
	}
	Lists.Reset();
	Hovered = nullptr;
	CounterBox.Reset();
	CounterFoot = nullptr;
	Verb = TEXT("Buy for");
	ColumnMid = TEXT("LEVEL");
	ColumnPrice = TEXT("PRICE");
	SAssignNew(Body, SVerticalBox);
	(this->*Tabs[Tab].Value)();

	TSharedRef<SVerticalBox> All = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Header(Glow, bForge)];
	auto Pick = [this](int32 Index)
	{
		return [this, Index]
		{
			Tab = Index;
			Laid.Reset();
			Picked = INDEX_NONE;
			Selected.Reset();
			Search.Reset();
			Kind = TEXT("All");
			Notice.Reset();
			Rolling.Reset();
			RolledTo = 0.f;
			Rebuild();
		};
	};
	if (Tabs.Num() > 1 && !bBench)
	{
		TSharedRef<SWrapBox> Row_ = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5.0, 5.0));
		for (int32 Index = 0; Index < Tabs.Num(); ++Index)
		{
			const bool bOpen = Index == Tab;
			Row_->AddSlot()[Press(Plate(Words(Tabs[Index].Key, 11, bOpen ? Hex(TEXT("FFE9C0")) : Dim, true), bOpen ? Hex(TEXT("5A2A10")) : Hex(TEXT("1C130C")), bOpen ? Hex(TEXT("FF9A4A")) : Line, 6.f, FMargin(12.f, 6.f), 1.f), Pick(Index))];
		}
		All->AddSlot().AutoHeight().Padding(0.f, 9.f, 0.f, 4.f)[Row_];
	}
	else if (Tabs.Num() > 1 && !bForge)
	{
		// At a bench there is only that bench, with its name on a brass plate.
		All->AddSlot().AutoHeight().Padding(0.f, 9.f, 0.f, 4.f)
		[
			Plate(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 11.f, 0.f)
				[
					SNew(SBox).WidthOverride(34.f).HeightOverride(34.f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Medal"))).ColorAndOpacity(Hex(TEXT("F08A3A")))]
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture(SignFor(Here), 17.f)]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Here, 16, Hex(TEXT("F8D890")), true)]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(11.f, 3.f, 0.f, 0.f)[Words(BenchOf(Here), 10, Hex(TEXT("E0CCA0")))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Press(Words(TEXT("All of this shop  ▸"), 10, Hex(TEXT("FFD890"))), [this] { bBench = false; Rebuild(); })],
				Hex(TEXT("3E2A13")), Gilt, 9.f, FMargin(9.f, 5.f, 14.f, 5.f), 1.f)
		];
	}
	TSharedPtr<SWidget> Middle = Body;
	if (!bForge)
	{
		SAssignNew(Rolling, SScrollBox) + SScrollBox::Slot().Padding(0.f, 4.f, 8.f, 0.f)[Body.ToSharedRef()];
		Middle = Rolling;
		if (Lists.Num())
		{
			Middle = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Rolling.ToSharedRef()]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 6.f, 0.f, 0.f)
				[
					SNew(SBox).WidthOverride(302.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Plate(SNew(SBox).MinDesiredHeight(180.f)[SAssignNew(CounterBox, SBox)], Hex(TEXT("17100B")), Line, 11.f, FMargin(14.f, 12.f), 1.f)]
						+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 10.f, 0.f, 0.f)[Plate(Purse(), Hex(TEXT("0F0A07")), Line, 11.f, FMargin(12.f, 10.f), 1.f)]
					]
				];
			Shelve();
		}
	}
	else
	{
		Rolling.Reset();
	}
	All->AddSlot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)[Middle.ToSharedRef()];
	if (!Notice.IsEmpty())
	{
		All->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Plate(Words(Notice, 11, Hex(TEXT("FFE9C0")), false, bForge ? 1440.f : 920.f), Hex(TEXT("2A1C0E")), Gilt.CopyWithNewOpacity(.7f), 7.f, FMargin(13.f, 7.f), 1.f)];
	}
	const bool bSpeaks = !Keeper.IsEmpty() && !bWar && Shop != TEXT("craft") && !Shop.ToString().StartsWith(TEXT("stall_"));
	TSharedRef<SHorizontalBox> Foot = SNew(SHorizontalBox);
	if (bSpeaks)
	{
		Foot->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 8.f, 0.f)[Broad(TEXT("◂  Talk"), false, [this] { Rolling.Reset(); Spoken = TEXT("\"Anything else?\""); SpokenAt = FPlatformTime::Seconds(); Talk(); })];
	}
	Foot->AddSlot().FillWidth(1.f)[Broad(bSpeaks ? TEXT("Leave counter") : TEXT("Step away"), true, [this] { OnClose.ExecuteIfBound(); })];
	All->AddSlot().AutoHeight().Padding(0.f, 9.f, 0.f, 0.f)[Foot];

	// Docked at the side, so that the room and its keeper stay in sight; the workbench and the War Table take the middle.
	const bool bWide = bForge || bWar;
	Root->SetContent(SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, bWide ? .66f : .12f)).Padding(bWide ? 14.f : 6.f)
	[
		SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(bWide ? HAlign_Center : HAlign_Right).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(bForge ? 1560.f : bWar ? 1100.f : 1010.f).HeightOverride(bForge ? 890.f : 900.f)[Frame(All, Glow)]
		]
	]);
	if (Rolling.IsValid() && RolledTo > 0.f)
	{
		Rolling->SetScrollOffset(RolledTo);
	}
}

// ---- the Cinder Forge

void SAshenTrade::Enhance()
{
	FAshenCharacter& Who = Game->Hero();
	Say(TEXT("Brannoch hammers what you own into something better. It asks for what the piece is made of, and from the fourth time for a Boss Core. Common pieces take 2, Magic 4, Rare 6, Legendary 8."));
	Verb = TEXT("Enhance for");
	for (const bool bWorn : { true, false })
	{
		Head(bWorn ? TEXT("Worn") : TEXT("In your bag"));
		Ledger();
		const TArray<FAshenItem>& From = bWorn ? Who.Worn : Who.Bag;
		for (int32 Index = 0; Index < From.Num(); ++Index)
		{
			const FAshenItem& Item = From[Index];
			const int32 Most = UAshenGame::MostEnhanced(Item);
			const bool bMore = Item.Enhanced < Most;
			bool bAll = bMore && Who.Gold >= Game->EnhanceGold(Item);
			TArray<TPair<FString, bool>> Needs;
			for (const TPair<FName, int32>& Each : bMore ? Game->EnhanceCost(Item) : TMap<FName, int32>())
			{
				const FAshenMaterial* Material = UAshenGame::MaterialOf(Each.Key);
				Needs.Emplace(FString::Printf(TEXT("%s %d/%d"), Material ? Material->Name : TEXT("?"), Game->Have(Each.Key), Each.Value), Game->Have(Each.Key) >= Each.Value);
				bAll &= Needs.Last().Value;
			}
			FLine& Mine = Piece(Item, bWorn ? FString(TEXT("worn")) : Item.SlotName(), bMore ? FString::Printf(TEXT("%d Cinders"), Game->EnhanceGold(Item)) : FString(TEXT("at its best")), bAll, [this, Index, bWorn] { Do([this, Index, bWorn] { return Game->Enhance(Index, bWorn); }, true); });
			Mine.Key = FString::Printf(TEXT("%s%d"), bWorn ? TEXT("w") : TEXT("b"), Index);
			Mine.Mid = FString::Printf(TEXT("+%d/%d"), Item.Enhanced, Most);
			Mine.bShut = !bMore;
			Mine.Card = [this, Item, Needs, bMore]() -> TSharedRef<SWidget>
			{
				if (!bMore)
				{
					return Words(TEXT("Nothing more can be hammered out of it."), 10, Dim, false, 262.f);
				}
				TSharedRef<SVerticalBox> Card = SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("Enhance %d → %d"), Item.Enhanced, Item.Enhanced + 1), 12, Gold, true)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)[Words(UAshenGame::Numbers(UAshenGame::Bettered(Item)), 10, Good, false, 262.f)];
				for (const TPair<FString, bool>& Each : Needs)
				{
					Card->AddSlot().AutoHeight()[Words(Each.Key, 10, Each.Value ? Good : Bad)];
				}
				return Card;
			};
		}
	}
	ColumnMid = TEXT("ENHANCED");
}

void SAshenTrade::Dragon()
{
	Say(TEXT("The hardest craft in the Ashen Reach. Dragon Scales, stock of the fourth tier, a high gem, Boss Cores and a crystal of the third grade are hammered over dragonfire into a Legendary piece stronger than anything that drops."));
	SWrapBox& Kinds = Grid();
	for (const TCHAR* Each : { TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet"), TEXT("Cape") })
	{
		const FName Slot(Each);
		FAshenItem Named;
		Named.Slot = Slot;
		Kinds.AddSlot()[Button(Named.SlotName(), DragonSlot == Slot, [this, Slot] { DragonSlot = Slot; Rebuild(); })];
	}
	Head(TEXT("Design"));
	SWrapBox& Designs = Grid();
	const TCHAR* Names[] = { TEXT("Tank: health and armor"), TEXT("Support: mana and cooldowns"), TEXT("Melee: damage and crits"), TEXT("Ranged: damage and crits"), TEXT("Mage: damage and cooldowns") };
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Designs.AddSlot()[Button(Names[Index], DragonDesign == Index, [this, Index] { DragonDesign = Index; Rebuild(); })];
	}
	Head(TEXT("Tempering crystal"), TEXT("Grown at the Arcanum from a ruby, sapphire, emerald, topaz, onyx or diamond."));
	SWrapBox& Mine = Grid();
	for (const TPair<FName, int32>& Each : Game->Hero().Crystals)
	{
		FString Which, Grade;
		Each.Key.ToString().Split(TEXT(":"), &Which, &Grade);
		if (FCString::Atoi(*Grade) >= 3)
		{
			const FName Key = Each.Key;
			Mine.AddSlot()[Chip(FString::Printf(TEXT("%s, grade %s  x%d"), *Which, *Grade, Each.Value), ElementColor(FName(*Which)), Crystal == Key, true, [this, Key] { Crystal = Key; Rebuild(); })];
		}
	}
	const UAshenGame::FDragonBill Bill = Game->DragonBill(DragonSlot);
	Head(TEXT("The bill"), FString::Printf(TEXT("%d Dragon Scales (%d)   ·   %d %s of tier 4 or better   ·   1 Onyx or Diamond   ·   %d Boss Core (%d)   ·   %d Cinders"), Bill.Scales, Game->Have(TEXT("dsc")), Bill.Stock, *Bill.Sort, Bill.Cores, Game->Have(TEXT("core")), Bill.Gold));
	Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 8.f)[Button(TEXT("Forge over dragonfire"), true, [this] { Do([this] { return Game->Dragonforge(DragonSlot, DragonDesign, Crystal); }); })];
}

void SAshenTrade::Repairs()
{
	const int32 Cost = Game->RepairCost();
	ColumnMid = TEXT("");
	ColumnPrice = TEXT("LEVEL");
	Say(TEXT("Blows wear a weapon down and blows taken wear armour. A broken piece gives nothing until it is mended."));
	Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 6.f)[Button(Cost > 0 ? FString::Printf(TEXT("Repair everything: %d Cinders"), Cost) : FString(TEXT("Nothing needs mending")), Cost > 0, [this] { Do([this] { return Game->RepairAll(); }, true); })];
	Ledger();
	for (const FAshenItem& Item : Game->Hero().Worn)
	{
		const float Left = FMath::Max(Item.Durability() - Item.Worn, 0.f);
		Piece(Item, FString::Printf(TEXT("%.0f of %.0f%s"), Left, Item.Durability(), Item.IsBroken() ? TEXT("  BROKEN") : TEXT("")), FString(), !Item.IsBroken(), [] {});
	}
}

void SAshenTrade::Tools()
{
	Verb = TEXT("Better it for");
	const TCHAR* Names[] = { TEXT("Pickaxe"), TEXT("Hatchet"), TEXT("Sickle") }, *Uses[] = { TEXT("ore veins"), TEXT("timber"), TEXT("flowers for the cauldron") }, *Ranks[] = { TEXT(""), TEXT("Copper"), TEXT("Iron"), TEXT("Steel"), TEXT("Mithril"), TEXT("Starmetal") };
	Say(TEXT("Every floor has ore to mine, timber to chop and flowers to pick, all with F. A node needs a tool of its rank or better, and a better one gathers more."));
	Ledger();
	for (int32 Which = 0; Which < 3; ++Which)
	{
		const int32 Now = Game->ToolRank(Which), Price = Game->ToolPrice(Which);
		Ware(FString(), FString::Printf(TEXT("%s %s"), Ranks[FMath::Clamp(Now, 0, 5)], Names[Which]), Plain,
			Price > 0 ? FString::Printf(TEXT("For %s. Next: %s, for %d rank-%d %s"), Uses[Which], Ranks[Now + 1], Which == 2 ? 5 : 8, Now, Which == 1 ? TEXT("wood") : TEXT("metal")) : FString(TEXT("The best there is")),
			Price > 0 ? FString::Printf(TEXT("%d Cinders"), Price) : FString(), Game->Hero().Gold >= Price, [this, Which] { Do([this, Which] { return Game->BetterTool(Which); }); });
	}
}

// ---- buying and selling

void SAshenTrade::Wares()
{
	Ledger();
	for (int32 Index = 0; Index < Game->Stock.Num(); ++Index)
	{
		const FAshenItem& Item = Game->Stock[Index];
		auto Buy = [this, Index](bool bWear)
		{
			Do([this, Index, bWear]
			{
				const FString Name = Game->Stock.IsValidIndex(Index) ? Game->Stock[Index].Name : FString();
				if (!Game->BuyStock(Index))
				{
					return FString(TEXT("Not enough Cinders, or your bag is full"));
				}
				Selected.Reset();
				return (bWear && Game->Equip(Game->Hero().Bag.Num() - 1) ? TEXT("Bought and put on ") : TEXT("Bought ")) + Name;
			}, true);
		};
		const bool bCan = Game->Hero().Gold >= Item.Price;
		FLine& Mine = Piece(Item, Item.SlotName() + (Item.Rarity >= 2 ? TEXT("   ★ featured") : TEXT("")) + (Game->IsUpgrade(Item) ? TEXT("   ▲ better than worn") : TEXT("")), FString::Printf(TEXT("%d Cinders"), Item.Price), bCan, [Buy] { Buy(false); });
		if (bCan && Game->CannotEquip(Item).IsEmpty())
		{
			Mine.More.Emplace(TEXT("Buy + Equip"), [Buy] { Buy(true); });
		}
	}
	if (Game->Stock.IsEmpty())
	{
		Say(TEXT("Sold out until you come back from the deep."));
	}
}

void SAshenTrade::Lay()
{
	const TArray<FAshenItem>& Bag = Game->Hero().Bag;
	for (auto It = Laid.CreateIterator(); It; ++It)
	{
		if (!Bag.IsValidIndex(*It) || Bag[*It].Locked)
		{
			It.RemoveCurrent();
		}
	}
	SWrapBox& Row_ = Grid();
	Row_.AddSlot()[SNew(SBox).Padding(FMargin(0.f, 7.f, 3.f, 0.f))[Words(TEXT("Select"), 10, Plain)]];
	for (int32 Rarity = 0; Rarity < 4; ++Rarity)
	{
		Row_.AddSlot()[Press(Plate(Words(Rarity == 3 ? TEXT("Legendary+") : RarityNames[Rarity], 10, Plain), Hex(TEXT("1C130C")), RarityColor(Rarity) * .8f, 5.f, FMargin(11.f, 5.f), 1.f), [this, Rarity]
		{
			// Pressed again, it takes them off.
			const TArray<FAshenItem>& Mine = Game->Hero().Bag;
			TArray<int32> Those;
			for (int32 Index = 0; Index < Mine.Num(); ++Index)
			{
				if (!Mine[Index].Locked && FMath::Min(Mine[Index].Rarity, 3) == Rarity)
				{
					Those.Add(Index);
				}
			}
			const bool bAll = Those.Num() && !Those.ContainsByPredicate([this](int32 Each) { return !Laid.Contains(Each); });
			for (const int32 Each : Those)
			{
				if (bAll) { Laid.Remove(Each); } else { Laid.Add(Each); }
			}
			Rebuild();
		})];
	}
	Row_.AddSlot()[Press(Plate(Words(TEXT("All"), 10, Plain), Hex(TEXT("1C130C")), Line, 5.f, FMargin(11.f, 5.f), 1.f), [this] { for (int32 Index = 0; Index < Game->Hero().Bag.Num(); ++Index) { if (!Game->Hero().Bag[Index].Locked) { Laid.Add(Index); } } Rebuild(); })];
	Row_.AddSlot()[Press(Plate(Words(TEXT("None"), 10, Plain), Hex(TEXT("1C130C")), Line, 5.f, FMargin(11.f, 5.f), 1.f), [this] { Laid.Reset(); Rebuild(); })];

	// The scales and the wheel take the same loot: it can be sold or broken down from either.
	const bool bSelling = Tabs[Tab].Key == TEXT("Sell");
	auto Yields = [](const TMap<FName, int32>& Of)
	{
		FString All;
		for (const TPair<FName, int32>& Each : Of)
		{
			const FAshenMaterial* Material = UAshenGame::MaterialOf(Each.Key);
			All += FString::Printf(TEXT("%s%d %s"), All.IsEmpty() ? TEXT("") : TEXT(", "), Each.Value, Material ? Material->Name : TEXT("?"));
		}
		return All;
	};
	auto SellThese = [this](TArray<int32> Going)
	{
		Do([this, Going]() mutable
		{
			Going.Sort([](int32 A, int32 B) { return A > B; });
			int32 Sold = 0;
			const int32 Before = Game->Hero().Gold;
			for (const int32 Each : Going)
			{
				Sold += Game->Sell(Each) ? 1 : 0;
			}
			Laid.Reset();
			Selected.Reset();
			return Sold ? FString::Printf(TEXT("Sold %d for %d Cinders"), Sold, Game->Hero().Gold - Before) : FString(TEXT("Nothing is on the scales"));
		});
	};
	auto BreakThese = [this](TArray<int32> Going)
	{
		Do([this, Going]
		{
			Laid.Reset();
			Selected.Reset();
			React(TEXT("break"));
			return Going.Num() ? Game->Salvage(Going, true) : FString(TEXT("Nothing is on the wheel"));
		});
	};
	Ledger();
	ColumnMid = TEXT("LEVEL");
	ColumnPrice = bSelling ? TEXT("VALUE") : TEXT("GIVES");
	Verb = TEXT("Sell for");
	for (int32 Index = 0; Index < Bag.Num(); ++Index)
	{
		const FAshenItem& Item = Bag[Index];
		const FString Gives = Yields(Game->SalvageYield(Item));
		FLine& Mine = Piece(Item, bSelling ? Item.SlotName() + (Game->IsUpgrade(Item) ? TEXT("   ▲ better than worn") : TEXT("")) : Gives, FString::Printf(TEXT("%d Cinders"), FMath::Max(1, Item.Price / 4)), true, [SellThese, Index] { SellThese({ Index }); });
		Mine.Key = FString::Printf(TEXT("b%d"), Index);
		Mine.Index = Index;
		Mine.bTick = true;
		Mine.bShut = Item.Locked;
		if (!Item.Locked)
		{
			Mine.More.Emplace(TEXT("Salvage"), [BreakThese, Index] { BreakThese({ Index }); });
		}
		Mine.More.Emplace(Item.Locked ? TEXT("Unlock") : TEXT("🔒 Lock"), [this, Index] { Game->ToggleLock(Index, false); Rebuild(); });
		Mine.Card = [this, Gives]() -> TSharedRef<SWidget> { return Words(TEXT("Salvages into ") + Gives, 10, Hex(TEXT("E8D8B0")), false, 262.f); };
	}
	if (Bag.IsEmpty())
	{
		Say(TEXT("Your bag is empty."));
	}
	int32 Worth = 0;
	TMap<FName, int32> Whole;
	for (const int32 Each : Laid)
	{
		Worth += FMath::Max(1, Bag[Each].Price / 4);
		for (const TPair<FName, int32>& Part : Game->SalvageYield(Bag[Each]))
		{
			Whole.FindOrAdd(Part.Key) += Part.Value;
		}
	}
	CounterFoot = [this, Worth, Whole, Yields, SellThese, BreakThese, bSelling]() -> TSharedRef<SWidget>
	{
		const TArray<int32> Going = Laid.Array();
		const bool bAny = Going.Num() > 0;
		TSharedRef<SVerticalBox> Foot = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Broad(FString::Printf(TEXT("Sell selected (%d)  ·  %dc"), Going.Num(), Worth), bAny && bSelling, [SellThese, Going, bAny] { if (bAny) { SellThese(Going); } }, 11)]
			+ SVerticalBox::Slot().AutoHeight()[Broad(FString::Printf(TEXT("Salvage selected (%d)"), Going.Num()), bAny && !bSelling, [BreakThese, Going, bAny] { if (bAny) { BreakThese(Going); } }, 11)];
		if (bAny)
		{
			Foot->AddSlot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)[Words(TEXT("Would give ") + Yields(Whole), 9, Dim, false, 262.f)];
		}
		return Foot;
	};
}

void SAshenTrade::Selling()
{
	Say(TEXT("Click pieces to select them, then sell or salvage the selection. Locked pieces are never taken."));
	Lay();
	// Monster parts go by the handful.
	bool bAny = false;
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		const FName Key(Each.Key);
		const int32 Have = Game->Have(Key), Price = UAshenGame::StuffPrice(Key);
		if (Have <= 0 || Price <= 0)
		{
			continue;
		}
		if (!bAny)
		{
			Head(TEXT("Monster parts"), TEXT("The smith uses these, so sell only what you will not forge."));
			Ledger();
			bAny = true;
		}
		FLine& Mine = Ware(IconOf(Key), Each.Name, Hex(Each.Colour), TEXT("Monster part"), FString::Printf(TEXT("%d Cinders"), Price * Have), true, [this, Key] { Do([this, Key] { return Game->SellStuff(Key, 0); }); }, FString::Printf(TEXT("%s\n%dc each."), Each.About, Price));
		Mine.Key = TEXT("m") + Key.ToString();
		Mine.Mid = FString::Printf(TEXT("x%d"), Have);
		Mine.Kind = TEXT("Materials");
		Mine.Verb = TEXT("Sell all for");
		Mine.More.Emplace(FString::Printf(TEXT("Sell one: %dc"), Price), [this, Key] { Do([this, Key] { return Game->SellStuff(Key, 1); }); });
	}
}

void SAshenTrade::Salvaging()
{
	Say(TEXT("Break gear down into crafting materials. Whites give the most raw stock; Magic, Rare and Legendary gear also give essences for catalysts. Salvaging a piece made for your class can teach its pattern."));
	Lay();
}

void SAshenTrade::Recipes()
{
	Say(TEXT("Every combination you forge is written down here. Forge it again to raise its mastery: Journeyman at 3, Expert at 6, Master at 10. Mastery betters the odds. Press one to lay it out on the workbench."));
	const FAshenCharacter& Who = Game->Hero();
	Ledger();
	for (const TPair<FString, int32>& Each : Who.Recipes)
	{
		TArray<FString> Bits;
		Each.Key.ParseIntoArray(Bits, TEXT("|"), false);
		if (Bits.Num() < 3)
		{
			continue;
		}
		FAshenBench Laying;
		Laying.Slot = FName(*Bits[0]);
		Laying.Pattern = Bits[1];
		FString Uses;
		FLinearColor Colour = Plain;
		int32 At = 2;
		for (const FAshenForgePart& Part : UAshenGame::PartsOf(Laying.Slot, Laying.Pattern))
		{
			const FAshenMaterial* Material = Bits.IsValidIndex(At) && Bits[At] != TEXT("-") ? UAshenGame::MaterialOf(FName(*Bits[At])) : nullptr;
			if (Material)
			{
				Laying.Parts.Add(Part.Key, FName(*Bits[At]));
				Uses += FString::Printf(TEXT("%s%s %s"), Uses.IsEmpty() ? TEXT("") : TEXT(", "), Material->Name, Part.Name);
				Colour = At == 2 ? FLinearColor(FColor::FromHex(Material->Colour)) : Colour;
			}
			++At;
		}
		const int32 Mastery = Each.Value >= 10 ? 3 : Each.Value >= 6 ? 2 : Each.Value >= 3 ? 1 : 0;
		const TCHAR* Ranks[] = { TEXT("★ Novice"), TEXT("★★ Journeyman"), TEXT("★★★ Expert"), TEXT("★★★★ Master") };
		Ware(FString(), Laying.Pattern, Colour, Uses, FString::Printf(TEXT("%s  %d×"), Ranks[Mastery], Each.Value), true, [this, Laying]
		{
			Game->Bench = Laying;
			Notice = TEXT("Laid out on the workbench");
			for (int32 Index = 0; Index < Tabs.Num(); ++Index)
			{
				Tab = Tabs[Index].Key == TEXT("Workbench") ? Index : Tab;
			}
			Rebuild();
		});
	}
	if (Who.Recipes.IsEmpty())
	{
		Say(TEXT("Nothing is written here yet. Forge something at the workbench."));
	}
	Head(TEXT("Discoveries"), TEXT("Some combinations are more than the sum of their parts."));
	struct FKnown { const TCHAR* Key; const TCHAR* Name; const TCHAR* Told; const TCHAR* Hint; };
	static const FKnown All[] = {
		{ TEXT("oath"), TEXT("Knight's Oath"), TEXT("Iron to cut, bronze to hold, silver to ward, leather to grip."), TEXT("A blade of four materials from the old guard manuals: something to cut, to hold, to ward and to grip.") },
		{ TEXT("cinder"), TEXT("Cinderheart"), TEXT("Emberwood and ruby: the piece never stops smouldering."), TEXT("A wood that never stops burning, joined to the stone of fire.") },
		{ TEXT("night"), TEXT("Nightglass"), TEXT("Obsidian and onyx: it drinks the light, and then the blood."), TEXT("Two kinds of black glass and stone, worked together.") },
		{ TEXT("frost"), TEXT("Frostbite"), TEXT("A cold edge of steel or mithril with a sapphire heart."), TEXT("A pale, keen metal around a stone of winter.") },
		{ TEXT("storm"), TEXT("Stormcaller"), TEXT("Copper carries the topaz spark."), TEXT("The softest metal, paired with the yellow stone of storms.") },
		{ TEXT("verd"), TEXT("Verdant"), TEXT("Living wood and an emerald: it grows on you."), TEXT("A living wood with a green stone set into it.") },
		{ TEXT("argent"), TEXT("Argent Ward"), TEXT("Silver plate trimmed with diamond: the dead fear it."), TEXT("Armour of the moon-metal, trimmed with the hardest stone.") },
		{ TEXT("mono"), TEXT("Monoforged"), TEXT("Every metal part from one ingot: 6% on what it does."), TEXT("Make every metal part from the same metal.") } };
	Ledger();
	for (const FKnown& Each : All)
	{
		const bool bHas = Who.Discoveries.Contains(FName(Each.Key));
		Ware(FString(), bHas ? FString(TEXT("✨ ")) + Each.Name : FString(TEXT("???")), bHas ? Gold : Dim, bHas ? Each.Told : Each.Hint, FString(), true, [] {}, FString(), bHas);
	}
}

void SAshenTrade::Fortune()
{
	const FAshenCharacter& Who = Game->Hero();
	const int32 Next = FMath::Max(1, Who.DeepestFloor), Price = 40 + Next * 6;
	Say(FString::Printf(TEXT("Peer at what waits on floor %d."), Next));
	if (Foretold == Next)
	{
		const FAshenZone Zone = FAshenZone::Of(Next);
		const int32 Great = FMath::DivideAndRoundUp(Next, 10) * 10;
		Body->AddSlot().AutoHeight().Padding(0.f, 8.f)[Plate(Words(FString::Printf(TEXT("\"I see %s: %s. The next Guardian, %s, waits on floor %d.\""), Zone.Name, Zone.Under, *FAshenGuardianDef::NameOn(Great), Great), 14, Hex(TEXT("E8D8FF")), false, 900.f), Well, Hex(TEXT("9A5ACF")), 10.f, FMargin(18.f, 14.f), 2.f)];
		return;
	}
	Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 8.f)[Button(FString::Printf(TEXT("Read my fortune (%d Cinders)"), Price), Who.Gold >= Price, [this, Next, Price]
	{
		Do([this, Next, Price]
		{
			if (Game->Hero().Gold < Price)
			{
				return FString(TEXT("Not enough Cinders"));
			}
			Game->Hero().Gold -= Price;
			Game->Save();
			Foretold = Next;
			return FString(TEXT("The glass clouds, and clears."));
		});
	})];
}

void SAshenTrade::Pouches()
{
	Ledger();
	this->Ware(FString(), TEXT("Another pouch"), Plain, FString::Printf(TEXT("Six more places. Your bag holds %d now."), Game->BagSpace()), Game->Hero().Pouches < 5 ? FString::Printf(TEXT("%d Cinders"), Game->PouchPrice()) : FString(TEXT("full")),
		Game->Hero().Gold >= Game->PouchPrice(), [this] { Do([this] { return Game->BuyPouch(); }); });
	for (const TCHAR* Each : { TEXT("rs"), TEXT("fe") })
	{
		const FName Key(Each);
		const FAshenShopItemRow Ware = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Key);
		this->Ware(FString(), Ware.DisplayName, Plain, Key == TEXT("rs") ? FString::Printf(TEXT("Read it with T to come home from any floor. You have %d."), Game->Hero().Potions.FindRef(Key))
			: FString::Printf(TEXT("Burns up in your place when you would fall. You have %d."), Game->Hero().Potions.FindRef(Key)), FString::Printf(TEXT("%d Cinders"), Game->PotionPrice(Key)), Game->Hero().Gold >= Game->PotionPrice(Key), [this, Key]
		{
			Do([this, Key] { return Game->Hero().Potions.FindRef(Key) >= (Key == TEXT("rs") ? 3 : 2) ? FString(TEXT("Your belt holds no more of those")) : Game->BuyPotion(Key) ? FString(TEXT("Bought")) : FString(TEXT("Not enough Cinders")); });
		});
	}
}

void SAshenTrade::Potions()
{
	struct FWare { const TCHAR* Key; const TCHAR* Icon; const TCHAR* About; };
	const FWare Wares_[] = { { TEXT("hp0"), TEXT("PotionHP"), TEXT("Restores 22% health") }, { TEXT("hp"), TEXT("PotionHP"), TEXT("Restores 40% health") }, { TEXT("hp2"), TEXT("PotionHP"), TEXT("Restores 60% health") }, { TEXT("hp3"), TEXT("PotionHP"), TEXT("Restores 85% health") },
		{ TEXT("mp0"), TEXT("PotionMP"), TEXT("Restores 30% mana") }, { TEXT("mp"), TEXT("PotionMP"), TEXT("Restores 60% mana") }, { TEXT("mp2"), TEXT("PotionMP"), TEXT("Restores 85% mana") }, { TEXT("mp3"), TEXT("PotionMP"), TEXT("Restores all mana") },
		{ TEXT("sp"), TEXT(""), TEXT("+20% speed for 20 seconds") }, { TEXT("ar"), TEXT(""), TEXT("+18% armor for 20 seconds") }, { TEXT("fu"), TEXT(""), TEXT("+20% damage for 20 seconds") }, { TEXT("rg"), TEXT(""), TEXT("Mends you for 10 seconds") },
		{ TEXT("rs"), TEXT(""), TEXT("Read with T to come home") }, { TEXT("fe"), TEXT(""), TEXT("Burns up in your place") } };
	Say(TEXT("Q drinks health and E drinks mana, weakest first. Tonics and scrolls are used from the bag's Supplies page."));
	ColumnMid = TEXT("CARRYING");
	Ledger();
	for (const FWare& Each : Wares_)
	{
		const FName Key(Each.Key);
		const FAshenShopItemRow Ware = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Key);
		const int32 Price = Game->PotionPrice(Key);
		const bool bCheap = Key == Game->Special();
		const bool bCan = Game->Hero().Gold >= Price;
		FLine& Mine = this->Ware(TEXT("Stuff/Pot_") + Key.ToString(), Ware.DisplayName, bCheap ? Good : Plain, bCheap ? FString(TEXT("Special, a quarter off")) : FString(Each.About), FString::Printf(TEXT("%d Cinders"), Price), bCan, [this, Key, Name = Ware.DisplayName]
		{
			Do([this, Key, Name] { return Game->BuyPotion(Key) ? TEXT("Bought ") + Name : FString(TEXT("Not enough Cinders")); });
		}, Each.About);
		Mine.Key = Key.ToString();
		Mine.Mid = FString::FromInt(Game->Hero().Potions.FindRef(Key));
		Mine.Kind = Mine.Key.StartsWith(TEXT("hp")) ? TEXT("Health") : Mine.Key.StartsWith(TEXT("mp")) ? TEXT("Mana") : Key == TEXT("rs") || Key == TEXT("fe") ? TEXT("Other") : TEXT("Tonics");
		if (bCan)
		{
			for (const int32 Many : { 5, 99 })
			{
				Mine.More.Emplace(Many == 5 ? TEXT("Buy 5") : TEXT("Buy max"), [this, Key, Many, Name = Ware.DisplayName]
				{
					Do([this, Key, Many, Name]
					{
						int32 Got = 0;
						while (Got < FMath::Min(Many, 20) && Game->BuyPotion(Key)) { ++Got; }
						return FString::Printf(TEXT("Bought %d %s"), Got, *Name);
					});
				});
			}
		}
	}
}

void SAshenTrade::Alchemy()
{
	const int32 Level = Game->AlchemyLevel();
	Say(FString::Printf(TEXT("Alchemy level %d. Each brew makes two potions, with a %d%% chance of a third. From level 4 a brew needs one flower fewer, and again from level 8. Flowers grow on every floor; pick them with your Sickle."), Level, Level * 8));
	SWrapBox& Held = Grid();
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		if (Each.Sort().StartsWith(TEXT("herb")) || FString(Each.Key).StartsWith(TEXT("gel")))
		{
			Held.AddSlot()[Chip(FString::Printf(TEXT("%s  %d"), Each.Name, Game->Have(Each.Key)), Hex(Each.Colour), false, Game->Have(Each.Key) > 0, [] {}, Each.About)];
		}
	}
	const TCHAR* Names[] = { TEXT("Minor"), TEXT("Standard"), TEXT("Greater") };
	for (const bool bMana : { false, true })
	{
		Head(bMana ? TEXT("Mana, from blue flowers") : TEXT("Health, from red flowers"));
		Ledger();
		for (int32 Quality = 0; Quality < 3; ++Quality)
		{
			const int32 Need = FMath::Max(1, (Quality == 2 ? 3 : 2) - (Level >= 4 ? 1 : 0) - (Level >= 8 ? 1 : 0));
			Ware(FString::Printf(TEXT("Stuff/Pot_%s%s"), bMana ? TEXT("mp") : TEXT("hp"), Quality == 0 ? TEXT("0") : Quality == 1 ? TEXT("") : TEXT("2")), FString::Printf(TEXT("%s %s"), Names[Quality], bMana ? TEXT("mana") : TEXT("health")), bMana ? Hex(TEXT("8AB4FF")) : Hex(TEXT("FF8A8A")),
				FString::Printf(TEXT("%d flower%s of rank %d or better%s"), Need, Need > 1 ? TEXT("s") : TEXT(""), Quality + 1, Quality == 2 ? TEXT(" and an Ooze Gel") : TEXT("")), TEXT("Brew"), true, [this, bMana, Quality] { Do([this, bMana, Quality] { return Game->Brew(bMana, Quality); }); });
		}
	}
}

// ---- the oracle, the tavern

void SAshenTrade::Boxes()
{
	Verb = TEXT("Open for");
	const TCHAR* Names[] = { TEXT("Rusty Strongbox"), TEXT("Gilded Coffer"), TEXT("Ashen Reliquary") }, *About[] = { TEXT("Mostly scrap, but sometimes a surprise. Legendary 2%"), TEXT("Magic or better. Rare 48%, Legendary 7%"), TEXT("Rare or Legendary only. Legendary 25%") };
	Say(TEXT("Everything is for sale, even luck. Each box of a kind costs a little more than the last."));
	Ledger();
	for (int32 Which = 0; Which < 3; ++Which)
	{
		Ware(FString(), Names[Which], RarityColor(Which + 1), About[Which], FString::Printf(TEXT("%d Cinders"), Game->CachePrice(Which)), Game->Hero().Gold >= Game->CachePrice(Which), [this, Which] { Do([this, Which] { return Game->OpenCache(Which); }); });
	}
}

void SAshenTrade::Bones()
{
	Say(TEXT("Two bone dice each. Beat the oracle's roll and win what you staked. Ties push, and Luck helps."));
	const int32 Unit = FMath::Max(10, FMath::RoundToInt(12.f * FMath::Pow(Game->Hero().DeepestFloor * 1.6f, 1.3f) / 10.f) * 10);
	SWrapBox& List = Grid();
	for (const int32 Times : { 1, 3, 10 })
	{
		const int32 Bet = Unit * Times;
		List.AddSlot()[Button(FString::Printf(TEXT("Stake %d Cinders"), Bet), Game->Hero().Gold >= Bet, [this, Bet] { Do([this, Bet] { return Game->Dice(Bet); }); })];
	}
}

void SAshenTrade::Table()
{
	Verb = TEXT("Order for");
	Ledger();
	Ware(FString(), TEXT("A hot meal"), Hex(TEXT("FFB45A")), FString::Printf(TEXT("Mutton, black bread and ember ale: +8%% health for three floors, health and mana restored. %s"), Game->Hero().Meal > 0 ? *FString::Printf(TEXT("%d floors left."), Game->Hero().Meal) : TEXT("")),
		FString::Printf(TEXT("%d Cinders"), Game->DinePrice()), Game->Hero().Gold >= Game->DinePrice(), [this] { Do([this] { return Game->Dine(); }, true); });
	Ware(FString(), TEXT("Sit by the fire"), Plain, TEXT("Health and mana restored."), TEXT("free"), true, [this] { Do([this] { return Game->Rest(); }); });
	Head(TEXT("Rumours"));
	const TCHAR* Rumours[] = { TEXT("\"Iron to cut, bronze to hold, silver to ward, leather to grip. The old guard swore by it.\""), TEXT("\"They say a wood that never stops burning, joined to the stone of fire, never cools.\""),
		TEXT("\"Holy light breaks the skeletons. Steel barely scratches a wraith.\""), TEXT("\"Every tenth floor has its Guardian, and it is always the same one. Learn it.\""), TEXT("\"A Ranger's bear loves honeycomb. Mind your fingers.\""),
		TEXT("\"Copper carries the yellow stone's spark better than any king's metal.\"") };
	Say(Rumours[(Game->Hero().Kills / 7 + Game->Hero().DeepestFloor) % UE_ARRAY_COUNT(Rumours)]);
}

// ---- the Adventurers' Guild

void SAshenTrade::RankBar()
{
	const int32 Now = Game->GuildRank();
	const TArray<UAshenGame::FRankName>& Ranks = UAshenGame::GuildRanks();
	const FAshenCharacter& Who = Game->Hero();
	const FLinearColor Hue = Hex(Ranks[Now].Colour);
	const bool bMore = Ranks.IsValidIndex(Now + 1);
	const float Share = bMore ? static_cast<float>(Who.Standing - Ranks[Now].Needs) / FMath::Max(1, Ranks[Now + 1].Needs - Ranks[Now].Needs) : 1.f;
	Body->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 6.f)
	[
		Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
			[
				SNew(SBox).WidthOverride(44.f).HeightOverride(44.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Medal"))).ColorAndOpacity(Hue)]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(FString(Ranks[Now].Name).Left(1), 16, Hex(TEXT("1A1208")), true)]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(FString(Ranks[Now].Name) + TEXT(" rank"), 14, Hue, true)]
				+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%d standing%s · %d/%d quests · %d completed"), Who.Standing, bMore ? *FString::Printf(TEXT(" · %d to %s"), Ranks[Now + 1].Needs - Who.Standing, Ranks[Now + 1].Name) : TEXT(""), Who.Quests.Num(), Game->QuestPlaces(), Who.QuestsDone), 9, Plain)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[SNew(SBox).HeightOverride(6.f)[SNew(SProgressBar).Percent(Share).FillColorAndOpacity(Hue)]]
			], Hex(TEXT("17100B")), Hue * .8f, 8.f, FMargin(12.f, 8.f), 1.5f)
	];
}

void SAshenTrade::Board()
{
	const FAshenCharacter& Who = Game->Hero();
	RankBar();
	Say(FString::Printf(TEXT("New notices go up every time you return to town. Accept up to %d at once; finished quests are handed in here at any guild."), Game->QuestPlaces()));
	struct FKind { const TCHAR* Key; const TCHAR* Name; const TCHAR* Colour; const TCHAR* Sign; };
	static const FKind Kinds[] = { { TEXT("kill"), TEXT("Extermination"), TEXT("C84A3A"), TEXT("⚔") }, { TEXT("elite"), TEXT("Elite Hunt"), TEXT("A05AE0"), TEXT("☠") }, { TEXT("boss"), TEXT("Boss Bounty"), TEXT("E0B030"), TEXT("♛") }, { TEXT("gather"), TEXT("Gathering"), TEXT("5AB05A"), TEXT("❦") }, { TEXT("deliver"), TEXT("Supply Run"), TEXT("B08A5A"), TEXT("❒") }, { TEXT("descend"), TEXT("Expedition"), TEXT("5A8AD0"), TEXT("⛏") }, { TEXT("rescue"), TEXT("Rescue"), TEXT("FF9A3A"), TEXT("♥") } };
	const TPair<const TCHAR*, const TCHAR*> Groups[] = { { TEXT("★ One-star notices"), TEXT("Quick work close to town") }, { TEXT("★★ Two-star notices"), TEXT("Longer hunts and deeper floors") }, { TEXT("★★★ Three-star contracts"), TEXT("The guild's hard jobs, paid accordingly") }, { TEXT("✦ Guild contracts"), TEXT("The hardest work there is") } };
	const FLinearColor Ink = Hex(TEXT("2A1C10")), Faded = Hex(TEXT("4A3420"));
	for (int32 Group = 0; Group < 4; ++Group)
	{
		TSharedRef<SWrapBox> Cork = SNew(SWrapBox).PreferredSize(930.f).InnerSlotPadding(FVector2D(14.0, 16.0));
		int32 Hung = 0;
		for (int32 Index = 0; Index < Who.Board.Num(); ++Index)
		{
			const FAshenQuest& Quest = Who.Board[Index];
			if (FMath::Clamp(Quest.Stars - 1, 0, 3) != Group)
			{
				continue;
			}
			++Hung;
			const FString Which = Quest.Kind.ToString();
			const FKind* Sort = Algo::FindByPredicate(Kinds, [&Which](const FKind& Each) { return Which == Each.Key; });
			const FLinearColor Hue = Hex(Sort ? Sort->Colour : TEXT("8A5A2A"));
			TSharedRef<SWrapBox> Pays = SNew(SWrapBox).PreferredSize(262.f).InnerSlotPadding(FVector2D(10.0, 3.0));
			Pays->AddSlot()[Coin(FString::Printf(TEXT("%dc"), Quest.Gold), 10, Ink)];
			Pays->AddSlot()[Words(FString::Printf(TEXT("✦ %d XP"), Quest.Experience), 10, Ink)];
			Pays->AddSlot()[Words(FString::Printf(TEXT("⬢ +%d"), Quest.Standing), 10, Ink)];
			for (const TPair<FName, int32>& Each : Quest.Pays)
			{
				const FAshenMaterial* Material = UAshenGame::MaterialOf(Each.Key);
				Pays->AddSlot()[SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 3.f, 0.f)[Picture(IconOf(Each.Key), 16.f)]
					+ SHorizontalBox::Slot().AutoWidth()[Words(FString::Printf(TEXT("%d %s"), Each.Value, Material ? Material->Name : TEXT("?")), 10, Ink)]];
			}
			const float Tilt = (static_cast<int32>(GetTypeHash(Quest.Title) % 7) - 3) * .4f;
			Cork->AddSlot()
			[
				SNew(SBox).WidthOverride(294.f).RenderTransformPivot(FVector2D(.5, 0.)).RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Tilt))))
				[
					SNew(SOverlay)
					+ SOverlay::Slot().Padding(0.f, 5.f, 0.f, 0.f)
					[
						Plate(SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(5.f)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Hue)]]
							+ SVerticalBox::Slot().AutoHeight().Padding(12.f, 8.f, 12.f, 11.f)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 9.f, 0.f)[Words(Sort ? Sort->Sign : TEXT("❖"), 18, Hue * .8f, true)]
									+ SHorizontalBox::Slot().FillWidth(1.f)
									[
										SNew(SVerticalBox)
										+ SVerticalBox::Slot().AutoHeight()[Words(FString(Sort ? Sort->Name : TEXT("Contract")) + TEXT(" · ") + FString::ChrN(FMath::Clamp(Quest.Stars, 1, 3), TEXT('★')) + FString::ChrN(3 - FMath::Clamp(Quest.Stars, 1, 3), TEXT('☆')), 9, Hex(TEXT("8A5A10")))]
										+ SVerticalBox::Slot().AutoHeight()[Words(Quest.Title, 13, Ink, true, 225.f)]
									]
								]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[SNew(STextBlock).Text(FText::FromString(Quest.Story)).Font(FCoreStyle::GetDefaultFontStyle("Italic", 9)).ColorAndOpacity(Faded).WrapTextAt(265.f)]
								+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("▸ ") + Quest.Goal, 11, Ink, true, 265.f)]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 8.f)[Pays]
								+ SVerticalBox::Slot().AutoHeight()[Broad(TEXT("Accept"), true, [this, Index] { Do([this, Index] { return Game->AcceptQuest(Index); }); }, 11)]
							], Hex(TEXT("EFE2C2")), Hex(TEXT("B89A64")), 2.f, FMargin(0.f), 1.f)
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[SNew(SBox).WidthOverride(13.f).HeightOverride(13.f)[SNew(SImage).Image(Box(FMath::Lerp(Hue, FLinearColor::White, .25f), Hex(TEXT("1A0E06")), 6.5f, 1.f))]]
				]
			];
		}
		if (Hung)
		{
			Head(Groups[Group].Key, Groups[Group].Value);
			Body->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[Plate(Cork, Hex(TEXT("7A5A36")), Hex(TEXT("4A3420")), 9.f, FMargin(14.f, 12.f, 14.f, 16.f), 6.f)];
		}
	}
	if (Who.Board.IsEmpty())
	{
		Say(TEXT("The board is bare. Come back after your next descent."));
	}
}

void SAshenTrade::Quests()
{
	const FAshenCharacter& Who = Game->Hero();
	RankBar();
	if (Who.Quests.IsEmpty())
	{
		Say(TEXT("No active quests. Take a notice from the Quest Board."));
	}
	SWrapBox& List = Grid();
	for (int32 Index = 0; Index < Who.Quests.Num(); ++Index)
	{
		const FAshenQuest& Quest = Who.Quests[Index];
		const bool bDone = Game->QuestDone(Quest);
		List.AddSlot()[SNew(SBox).WidthOverride(326.f)
		[
			Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(Quest.Title, 14, bDone ? Good : Gold, true, 296.f)]
				+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%s   %d/%d"), *Quest.Goal, Game->QuestProgress(Quest), Quest.Need), 11, Plain, false, 296.f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)[Button(TEXT("Hand in"), bDone, [this, Index, bDone] { Do([this, Index, bDone] { return bDone ? Game->HandIn(Index) : FString(TEXT("Not finished yet")); }); })]
					+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Abandon"), false, [this, Index] { Do([this, Index] { return Game->LeaveQuest(Index); }); })]
				], Well, bDone ? Good : Line, 9.f, FMargin(13.f, 10.f), 2.f)
		]];
	}
}

void SAshenTrade::Rank()
{
	const int32 Now = Game->GuildRank();
	const TArray<UAshenGame::FRankName>& Ranks = UAshenGame::GuildRanks();
	Say(FString::Printf(TEXT("%s rank, with %d standing. %d quests completed.%s"), Ranks[Now].Name, Game->Hero().Standing, Game->Hero().QuestsDone,
		Ranks.IsValidIndex(Now + 1) ? *FString::Printf(TEXT(" %d more makes you %s."), Ranks[Now + 1].Needs - Game->Hero().Standing, Ranks[Now + 1].Name) : TEXT(" There is no higher rank. Well done.")));
	for (int32 Index = 0; Index < Ranks.Num(); ++Index)
	{
		Body->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			Plate(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(120.f)[Words(Ranks[Index].Name, 14, Index <= Now ? Hex(Ranks[Index].Colour) : Dim, true)]]
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(90.f)[Words(FString::FromInt(Ranks[Index].Needs), 11, Dim)]]
				+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Ranks[Index].Perks, 11, Index <= Now ? Plain : Dim, false, 680.f)],
				Well, Index == Now ? Hex(Ranks[Index].Colour) : Line, 8.f, FMargin(12.f, 8.f), Index == Now ? 2.5f : 1.5f)
		];
	}
}

void SAshenTrade::Store()
{
	const int32 Rank_ = Game->GuildRank();
	const UAshenGame::FRankName& Mine_ = UAshenGame::GuildRanks()[Rank_];
	Body->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)
	[
		Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 11.f, 0.f)[Words(TEXT("⬢"), 24, Hex(Mine_.Colour), true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(FString(Mine_.Name) + TEXT(" rank"), 14, Hex(Mine_.Colour), true)]
				+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%d%% member discount · %d standing"), Rank_ * 3, Game->Hero().Standing), 9, Plain)]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(16.f, 0.f, 0.f, 0.f)[Words(TEXT("The quartermaster sells what the guild has hauled out of the deep. Higher ranks open the better shelves."), 10, Hex(TEXT("CDBB9A")), false, 330.f)],
			Hex(TEXT("17100B")), Hex(Mine_.Colour) * .6f, 8.f, FMargin(13.f, 8.f), 1.f)
	];
	ColumnMid = TEXT("HAVE / RANK");
	struct FShelf { const TCHAR* Name; TFunction<bool(const FAshenMaterial&)> Holds; };
	const FShelf Shelves[] = {
		{ TEXT("Monster parts"), [](const FAshenMaterial& M) { return M.Sort() == TEXT("part") && M.Tier() <= 1; } },
		{ TEXT("Choice parts"), [](const FAshenMaterial& M) { return M.Sort() == TEXT("part") && M.Tier() == 2; } },
		{ TEXT("Prime parts"), [](const FAshenMaterial& M) { return M.Sort() == TEXT("part") && M.Tier() >= 3; } },
		{ TEXT("Elemental motes"), [](const FAshenMaterial& M) { return M.Sort() == TEXT("elem"); } },
		{ TEXT("Basic materials"), [](const FAshenMaterial& M) { const FString S = M.Sort(); return (S == TEXT("metal") || S == TEXT("wood") || S == TEXT("leather") || S == TEXT("cloth")) && M.Tier() <= 2; } },
		{ TEXT("Fine materials"), [](const FAshenMaterial& M) { const FString S = M.Sort(); return (S == TEXT("metal") || S == TEXT("wood") || S == TEXT("leather") || S == TEXT("cloth")) && M.Tier() >= 3; } },
		{ TEXT("Gems"), [](const FAshenMaterial& M) { return M.Sort() == TEXT("gem"); } },
		{ TEXT("Flowers"), [](const FAshenMaterial& M) { return M.Sort().StartsWith(TEXT("herb")); } } };
	Ledger();
	for (const FShelf& Shelf : Shelves)
	{
		for (const UAshenGame::FGuildWare& One : Game->GuildStore())
		{
			const FAshenMaterial* Material = UAshenGame::MaterialOf(One.Key);
			if (!Material || !Shelf.Holds(*Material))
			{
				continue;
			}
			const FName Key = One.Key;
			const bool bOpen = Rank_ >= One.Rank;
			auto Buy = [this, Key](int32 Many) { return [this, Key, Many] { Do([this, Key, Many] { return Game->BuyWare(Key, Many); }); }; };
			FLine& Mine = Ware(IconOf(Key), Material->Name, Hex(Material->Colour), bOpen ? FString(Shelf.Name) : FString::Printf(TEXT("Locked · %s"), UAshenGame::GuildRanks()[One.Rank].Name), FString::Printf(TEXT("%d Cinders"), One.Price), bOpen && Game->Hero().Gold >= One.Price, Buy(1), Material->About);
			Mine.Key = Key.ToString();
			Mine.Mid = bOpen ? FString::Printf(TEXT("have %d"), Game->Have(Key)) : FString::Printf(TEXT("%s rank"), UAshenGame::GuildRanks()[One.Rank].Name);
			Mine.Kind = Shelf.Name;
			Mine.bShut = !bOpen;
			if (bOpen)
			{
				Mine.Quick = { TPair<FString, TFunction<void()>>(TEXT("Buy"), Buy(1)), TPair<FString, TFunction<void()>>(TEXT("×5"), Buy(5)), TPair<FString, TFunction<void()>>(TEXT("×10"), Buy(10)) };
			}
		}
	}
}

void SAshenTrade::Armoury()
{
	const int32 Rank_ = Game->GuildRank();
	Game->StockGuild();
	RankBar();
	Say(FString::Printf(TEXT("Guild members get first pick of what the guild hauls back. %d%% off guild gear at your rank; higher ranks stock better gear and rarer provisions."), Rank_ * 4));
	Head(TEXT("Guild armory"));
	Ledger();
	for (int32 Index = 0; Index < Game->GuildGear.Num(); ++Index)
	{
		const FAshenItem& Item = Game->GuildGear[Index];
		const int32 Price = Game->GuildPrice(Item);
		const bool bCan = Game->Hero().Gold >= Price;
		auto Buy = [this, Index](bool bWear)
		{
			Do([this, Index, bWear]
			{
				const FString Name = Game->GuildGear.IsValidIndex(Index) ? Game->GuildGear[Index].Name : FString();
				if (!Game->BuyGuildGear(Index))
				{
					return FString(TEXT("Not enough Cinders, or your bag is full"));
				}
				Selected.Reset();
				return (bWear && Game->Equip(Game->Hero().Bag.Num() - 1) ? TEXT("Bought and put on ") : TEXT("Bought ")) + Name;
			}, true);
		};
		FLine& Mine = Piece(Item, TEXT("Guild · ") + Item.SlotName() + (Game->IsUpgrade(Item) ? TEXT("   ▲ better than worn") : TEXT("")), FString::Printf(TEXT("%d Cinders"), Price), bCan, [Buy] { Buy(false); });
		if (bCan && Game->CannotEquip(Item).IsEmpty())
		{
			Mine.More.Emplace(TEXT("Buy + Equip"), [Buy] { Buy(true); });
		}
	}
	if (Game->GuildGear.IsEmpty())
	{
		Say(TEXT("Sold out until your next descent."));
	}
	Head(TEXT("Guild provisions"));
	Ledger();
	for (const FName& Key : Game->GuildSupplies())
	{
		const FAshenShopItemRow Row_ = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Key);
		const int32 Price = Game->PotionPrice(Key);
		FLine& Mine = Ware(TEXT("Stuff/Pot_") + Key.ToString(), Row_.DisplayName, Plain, TEXT("Supply"), FString::Printf(TEXT("%d Cinders"), Price), Game->Hero().Gold >= Price, [this, Key, Name = Row_.DisplayName]
		{
			Do([this, Key, Name] { return Game->BuyPotion(Key) ? TEXT("Bought ") + Name : FString(TEXT("Not enough Cinders")); });
		});
		Mine.Key = TEXT("s") + Key.ToString();
		Mine.Mid = FString::Printf(TEXT("have %d"), Game->Hero().Potions.FindRef(Key));
		Mine.Kind = TEXT("Supplies");
	}
}

void SAshenTrade::Bounties()
{
	Say(TEXT("Study a creature until its page in the Bestiary is full (50 of a race, 15 of a kind), then claim the guild's bounty here."));
	Ledger();
	const FAshenCharacter& Who = Game->Hero();
	TArray<TPair<FName, int32>> Entries;
	for (const TPair<FName, int32>& Each : Who.Slain)
	{
		if (!Each.Key.IsNone() && !Who.Bounties.Contains(Each.Key))
		{
			Entries.Emplace(Each.Key, Each.Value);
		}
	}
	Entries.Sort([](const TPair<FName, int32>& A, const TPair<FName, int32>& B) { return static_cast<float>(A.Value) / UAshenGame::MasteredAt(A.Key) > static_cast<float>(B.Value) / UAshenGame::MasteredAt(B.Key); });
	for (const TPair<FName, int32>& Each : Entries)
	{
		FString Race = Each.Key.ToString(), Role;
		Race.Split(TEXT(":"), &Race, &Role);
		const FAshenRaceRow Row = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), FName(*Race));
		const FString* Named = Row.RoleNames.Find(FName(*Role));
		const int32 Need = UAshenGame::MasteredAt(Each.Key);
		const bool bDone = Each.Value >= Need;
		const FName Key = Each.Key;
		Ware(FString(), Row.DisplayName + (Role.IsEmpty() ? FString() : TEXT(" ") + (Named ? *Named : Role)), bDone ? Good : Plain, FString::Printf(TEXT("%d / %d slain"), FMath::Min(Each.Value, Need), Need), bDone ? TEXT("Claim") : TEXT(""), bDone,
			[this, Key] { Do([this, Key] { return Game->ClaimBounty(Key); }); });
	}
}

// ---- the Arcanum

void SAshenTrade::Crystals()
{
	Say(TEXT("Grow a crystal from an element's motes and a gem, then set it in a piece: an effect on hit and damage for a weapon, the element's own strength for the rest. The gem sets the grade. Each piece holds one; another replaces it."));
	Head(TEXT("1   Element"));
	SWrapBox& Motes = Grid();
	for (const FName& Each : UAshenGame::Elements())
	{
		const int32 Count = Game->Have(UAshenGame::MoteOf(Each));
		Motes.AddSlot()[Chip(FString::Printf(TEXT("%s  %d"), *AshenStyle::Said(Each), Count), ElementColor(Each), Element == Each, Count >= 5, [this, Each] { Element = Each; Rebuild(); }, TEXT("Motes come from monsters of that element."))];
	}
	Head(TEXT("2   Gem"));
	SWrapBox& Gems = Grid();
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		if (Each.Sort() == TEXT("gem"))
		{
			const FName Key(Each.Key);
			Gems.AddSlot()[Chip(FString::Printf(TEXT("%s  %d   grade %d"), Each.Name, Game->Have(Key), Each.Tier()), Hex(Each.Colour), Gem == Key, Game->Have(Key) > 0, [this, Key] { Gem = Key; Rebuild(); })];
		}
	}
	if (const FAshenMaterial* Stone = UAshenGame::MaterialOf(Gem); Stone && !Element.IsNone())
	{
		FAshenItem Weapon, Armour;
		Weapon.Slot = TEXT("Weapon");
		Weapon.Level = Armour.Level = FMath::Max(Game->Hero().DeepestFloor, 1);
		Armour.Slot = TEXT("Armor");
		UAshenGame::CrystalAdds(Element, Stone->Tier(), Weapon, 1.f);
		UAshenGame::CrystalAdds(Element, Stone->Tier(), Armour, 1.f);
		Body->AddSlot().AutoHeight().Padding(0.f, 8.f)[Plate(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Words(FString::Printf(TEXT("%s Crystal, grade %d.   In a weapon: %s.   In the rest: %s.\nTakes %d motes, 1 %s and Cinders."), *AshenStyle::Said(Element), Stone->Tier(), *UAshenGame::Numbers(Weapon), *UAshenGame::Numbers(Armour), 3 + 2 * Stone->Tier(), Stone->Name), 11, ElementColor(Element), true, 760.f)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Button(TEXT("Grow"), true, [this] { Do([this] { return Game->GrowCrystal(Element, Gem); }); })], Well, ElementColor(Element), 9.f, FMargin(12.f))];
	}
	Head(TEXT("3   Your crystals"));
	SWrapBox& Mine = Grid();
	for (const TPair<FName, int32>& Each : Game->Hero().Crystals)
	{
		FString Which, Grade;
		Each.Key.ToString().Split(TEXT(":"), &Which, &Grade);
		const FName Key = Each.Key;
		Mine.AddSlot()[Chip(FString::Printf(TEXT("%s, grade %s  x%d"), *Which, *Grade, Each.Value), ElementColor(FName(*Which)), Crystal == Key, true, [this, Key] { Crystal = Key; Rebuild(); })];
	}
	if (Game->Hero().Crystals.FindRef(Crystal) > 0)
	{
		Head(TEXT("4   Set it in"));
		Ledger();
		for (const bool bWorn : { true, false })
		{
			const TArray<FAshenItem>& Items = bWorn ? Game->Hero().Worn : Game->Hero().Bag;
			for (int32 Index = 0; Index < Items.Num(); ++Index)
			{
				Piece(Items[Index], (bWorn ? FString(TEXT("worn   ")) : FString()) + (Items[Index].CrystalGrade ? FString::Printf(TEXT("replaces %s %d"), *Items[Index].Crystal.ToString(), Items[Index].CrystalGrade) : FString(TEXT("no crystal"))), TEXT("Set"), true,
					[this, Index, bWorn] { Do([this, Index, bWorn] { return Game->SetCrystal(Crystal, Index, bWorn); }, true); });
			}
		}
	}
}

void SAshenTrade::Enchanting()
{
	Verb = TEXT("Bind it for");
	const FAshenItem* Weapon = Game->WornIn(TEXT("Weapon"));
	Say(TEXT("An element bound along the edge of the weapon you hold. It glows with it. The first enchantment adds 8% damage; another only changes the element. Twelve motes and 200 Cinders."));
	Say(Weapon ? FString::Printf(TEXT("Holding: %s%s"), *Weapon->Name, Weapon->Enchant.IsNone() ? TEXT("") : *FString::Printf(TEXT(", carrying %s"), *AshenStyle::Said(Weapon->Enchant))) : FString(TEXT("Hold a weapon first.")));
	Ledger();
	for (const FName& Each : UAshenGame::Elements())
	{
		const int32 Count = Game->Have(UAshenGame::MoteOf(Each));
		Ware(FString(), AshenStyle::Said(Each), ElementColor(Each), FString::Printf(TEXT("%d of 12 motes"), Count), TEXT("200 Cinders"), Count >= 12 && Game->Hero().Gold >= 200, [this, Each] { Do([this, Each] { return Game->EnchantWeapon(Each); }, true); }, FString(), Weapon && Weapon->Enchant == Each);
	}
}

void SAshenTrade::Scabbards()
{
	const FAshenSheath& Now = Game->Hero().Sheath;
	SheathBody = SheathBody.IsNone() ? Now.Body : SheathBody;
	SheathTrim = SheathTrim.IsNone() ? Now.Trim : SheathTrim;
	SheathDesign = SheathDesign == INDEX_NONE ? Now.Design : SheathDesign;
	Say(TEXT("A scabbard made to order. The body sets its colour and finish; the fittings make the throat, bands and chape. Only for looks. It hangs on your hip, or on your back for a great blade."));
	Head(TEXT("Body"), TEXT("3 of the material"));
	SWrapBox& Bodies = Grid();
	Head(TEXT("Fittings"), TEXT("2 of the metal"));
	SWrapBox& Trims = Grid();
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		const FString Sort = Each.Sort();
		const FName Key(Each.Key);
		if (Sort == TEXT("leather") || Sort == TEXT("wood") || Sort == TEXT("metal"))
		{
			Bodies.AddSlot()[Chip(FString::Printf(TEXT("%s  %d"), Each.Name, Game->Have(Key)), Hex(Each.Colour), SheathBody == Key, Key == Now.Body || Game->Have(Key) >= 3, [this, Key] { SheathBody = Key; Rebuild(); })];
		}
		if (Sort == TEXT("metal"))
		{
			Trims.AddSlot()[Chip(FString::Printf(TEXT("%s  %d"), Each.Name, Game->Have(Key)), Hex(Each.Colour), SheathTrim == Key, Key == Now.Trim || Game->Have(Key) >= 2, [this, Key] { SheathTrim = Key; Rebuild(); })];
		}
	}
	Head(TEXT("Design"));
	SWrapBox& Designs = Grid();
	const TCHAR* Names[] = { TEXT("Knightly"), TEXT("Dwarven"), TEXT("Eastern"), TEXT("Gothic"), TEXT("Northern"), TEXT("Regal"), TEXT("Runed"), TEXT("Sylvan"), TEXT("Verdant"), TEXT("Drake"), TEXT("Night"), TEXT("Ottoman"), TEXT("Relic") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		Designs.AddSlot()[Button(Names[Index], SheathDesign == Index, [this, Index] { SheathDesign = Index; Rebuild(); })];
	}
	const int32 Price = Game->SheathPrice(SheathBody, SheathTrim, SheathDesign);
	Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 12.f)[Button(Price > 0 ? FString::Printf(TEXT("Have it made: %d Cinders"), Price) : FString(TEXT("This is the one you wear")), Price > 0, [this] { Do([this] { return Game->MakeSheath(SheathBody, SheathTrim, SheathDesign); }, true); })];
}

// ---- the Beast Pen and the Charnel House

void SAshenTrade::Companion()
{
	const FAshenCharacter& Who = Game->Hero();
	const FName Now = Game->CompanionKind();
	if (Who.HeroClass != TEXT("Ranger"))
	{
		Say(Who.HeroClass == TEXT("Necromancer") ? TEXT("Your Abomination is Sister Morrow's work, not mine. Ask at the Charnel House.") : TEXT("Only Rangers keep a companion. But you may look."));
	}
	else
	{
		Say(FString::Printf(TEXT("Level %d (never above your own), bond %d of 20. It learns from every fight at your side."), Who.PetLevel, Who.Bond));
	}
	Ledger();
	for (const FName Pet : { FName(TEXT("wolf")), FName(TEXT("lynx")), FName(TEXT("bear")) })
	{
		const FAshenPetRow Info = AshenData::Row<FAshenPetRow>(TEXT("DT_Pets"), Pet);
		Ware(FString(), Info.DisplayName, Now == Pet ? Gold : Plain, Info.Description, Now == Pet ? TEXT("with you") : TEXT("Take"), true, [this, Pet, Name = Info.DisplayName]
		{
			Do([this, Pet, Name] { return Game->ChoosePet(Pet) ? Name + TEXT(" comes with you") : FString(TEXT("Only Rangers keep a companion")); }, true);
		}, Info.Style, Now == Pet);
	}
}

void SAshenTrade::Food()
{
	Say(TEXT("Feeding raises the bond: every level gives 4% health and 3% damage, and each beast has a gift of its own. A favourite meal counts four times as much."));
	struct FFood { const TCHAR* Key; const TCHAR* Name; const TCHAR* About; int32 Price; };
	const FFood Foods[] = { { TEXT("kibble"), TEXT("Trail Kibble"), TEXT("Dried meat and grain. Any companion eats it."), 40 }, { TEXT("broth"), TEXT("Bone Broth"), TEXT("The wolf's favourite."), 160 }, { TEXT("honey"), TEXT("Wild Honeycomb"), TEXT("The war bear's favourite."), 160 },
		{ TEXT("jerky"), TEXT("Hunter's Jerky"), TEXT("The lynx's favourite."), 160 } };
	Ledger();
	for (const FFood& Each : Foods)
	{
		const int32 Price = FMath::RoundToInt(Each.Price * (1.f + Game->Hero().Level / 25.f));
		const FName Key(Each.Key);
		Ware(FString(), Each.Name, Plain, Each.About, FString::Printf(TEXT("%d Cinders"), Price), Game->Hero().Gold >= Price, [this, Key] { Do([this, Key] { return Game->FeedPet(Key); }); });
	}
}

void SAshenTrade::Training()
{
	const FAshenCharacter& Who = Game->Hero();
	const bool bRanger = Who.HeroClass == TEXT("Ranger");
	Say(bRanger ? TEXT("Leave a second companion here and Maren trains it: it learns half of what the one at your side learns. Each gains 6% health and 4.5% damage a level, and never passes your own level.") : TEXT("Only Rangers keep companions to train. But you may look."));
	Ledger();
	for (const FName Pet : { FName(TEXT("wolf")), FName(TEXT("lynx")), FName(TEXT("bear")) })
	{
		const FAshenPetRow Info = AshenData::Row<FAshenPetRow>(TEXT("DT_Pets"), Pet);
		const bool bHere = Game->CompanionKind() == Pet, bLearns = Who.Training == Pet;
		FString Knows;
		for (const UAshenGame::FManual& Each : UAshenGame::ManualKinds())
		{
			if (const int32 Times = Game->TaughtOf(Pet, Each.Key))
			{
				Knows += FString::Printf(TEXT("\n%s %d of %d"), Each.Name, Times, UAshenGame::MostTaught);
			}
		}
		Ware(FString(), Info.DisplayName, bHere || bLearns ? Gold : Plain, FString::Printf(TEXT("Level %d. "), Game->LevelOf(Pet)) + (bHere ? TEXT("At your side.") : bLearns ? TEXT("At school with Maren.") : TEXT("At rest.")) + Knows, bHere ? TEXT("with you") : bLearns ? TEXT("Bring it home") : TEXT("Train here"), bRanger && !bHere,
			[this, Pet] { Do([this, Pet] { return Game->Train(Pet); }); }, FString(), bLearns);
	}
	Head(TEXT("Training Manuals"), TEXT("Rare finds from Guardians, named ones and leaders. Each teaches the companion at your side for good."));
	Ledger();
	for (const UAshenGame::FManual& Each : UAshenGame::ManualKinds())
	{
		const FName Key(Each.Key);
		const int32 Held = Who.Manuals.FindRef(Key);
		Ware(FString(), Each.Name, Held ? Good : Dim, FString::Printf(TEXT("%s, up to %d times. You have %d."), Each.Gives, UAshenGame::MostTaught, Held), TEXT("Read"), Held > 0 && bRanger, [this, Key] { Do([this, Key] { return Game->ReadManual(Key); }, true); });
	}
}

void SAshenTrade::Rekindling()
{
	const bool bLit = Game->Hero().bEmber;
	Head(TEXT("The Last Ember"), bLit ? TEXT("lit") : TEXT("burnt out"));
	Say(TEXT("When you fall with no Phoenix Feather left, it burns out and you rise where you fell, whole again. You can carry only one, and it can be lit nowhere else."));
	bool bAll = !bLit;
	Ledger();
	for (const UAshenGame::FEmberNeed& Each : Game->EmberBill())
	{
		const bool bHas = Each.Have >= Each.Need;
		bAll &= bHas;
		Ware(Has(IconOf(Each.Key)) ? IconOf(Each.Key) : FString(), Each.Name, bHas ? Good : Plain, TEXT("The table asks for this"), FString::Printf(TEXT("%d of %d"), Each.Have, Each.Need), bHas, [] {});
	}
	Body->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 12.f)[Button(bLit ? TEXT("You already carry one") : TEXT("Light the ember"), bAll, [this] { Do([this] { return Game->LightEmber(); }, true); })];
}

void SAshenTrade::PetGear()
{
	Ledger();
	for (const bool bCollar : { false, true })
	{
		const TArray<UAshenGame::FPetGear>& Gear = UAshenGame::PetGear(bCollar);
		const int32 Now = bCollar ? Game->Hero().Collar : Game->Hero().Barding;
		for (int32 Index = 0; Index < Gear.Num(); ++Index)
		{
			const FString About = bCollar ? FString::Printf(TEXT("+%.0f%% damage"), Gear[Index].Damage * 100.f) : FString::Printf(TEXT("+%.0f%% health"), Gear[Index].Health * 100.f);
			Ware(FString(), Gear[Index].Name, Index < Now ? Good : Plain, FString::Printf(TEXT("%s   needs level %d"), *About, Gear[Index].Level), Index < Now ? FString(TEXT("fitted")) : FString::Printf(TEXT("%d Cinders"), Gear[Index].Price),
				Index < Now || Game->Hero().Gold >= Gear[Index].Price, [this, Index, Now, bCollar] { Do([this, Index, Now, bCollar] { return Index == Now ? Game->BuyPetGear(bCollar) : FString(Index < Now ? TEXT("Already fitted") : TEXT("Fit the one before it first")); }, true); });
		}
	}
}

void SAshenTrade::GraftPage()
{
	const FAshenCharacter& Who = Game->Hero();
	Say(Who.HeroClass == TEXT("Necromancer") ? FString::Printf(TEXT("Your Abomination is level %d. One graft to a place: head, arms, back, hide and legs. Each takes monster parts and %d Cinders; a new one replaces the old."), Who.PetLevel, (40 + 4 * FMath::Max(Who.Level, 1)) * 10)
		: FString(TEXT("Only a Necromancer has an Abomination to sew these onto. But you may look.")));
	const TPair<const TCHAR*, const TCHAR*> Places[] = { { TEXT("head"), TEXT("Head") }, { TEXT("arms"), TEXT("Arms") }, { TEXT("back"), TEXT("Back") }, { TEXT("hide"), TEXT("Hide") }, { TEXT("legs"), TEXT("Legs") } };
	for (const TPair<const TCHAR*, const TCHAR*>& Place : Places)
	{
		Head(Place.Value);
		Ledger();
		for (const UAshenGame::FGraft& Graft : UAshenGame::Grafts())
		{
			if (FCString::Strcmp(Graft.Place, Place.Key) != 0)
			{
				continue;
			}
			FString Needs;
			bool bAll = true;
			TArray<FString> Parts;
			FString(Graft.Needs).ParseIntoArray(Parts, TEXT(","));
			for (const FString& Part : Parts)
			{
				FString Key, Count;
				Part.Split(TEXT(":"), &Key, &Count);
				const FAshenMaterial* Material = UAshenGame::MaterialOf(FName(*Key));
				Needs += FString::Printf(TEXT("\n%s %d/%s"), Material ? Material->Name : TEXT("?"), Game->Have(FName(*Key)), *Count);
				bAll &= Game->Have(FName(*Key)) >= FCString::Atoi(*Count);
			}
			const FName* Sewn = Who.Grafts.Find(Graft.Place);
			const FName Key(Graft.Key);
			const bool bOn = Sewn && *Sewn == Key;
			Ware(FString(), Graft.Name, bOn ? Good : Plain, FString(Graft.About) + Needs, bOn ? TEXT("sewn on") : TEXT("Sew"), bOn || bAll, [this, Key] { Do([this, Key] { return Game->SewGraft(Key); }, true); }, FString(), bOn);
		}
	}
}

// ---- the trades of the hands

void SAshenTrade::Professions()
{
	Say(TEXT("Every trade gets better with use. A practised hand works faster, now and then gets one more, and may refine and cook what others cannot."));
	SWrapBox& List = Grid();
	for (const FAshenTradeOfHands& Each : UAshenGame::Trades())
	{
		const FLinearColor Hue(FColor((Each.Colour >> 16) & 255, (Each.Colour >> 8) & 255, Each.Colour & 255));
		const int32 Level = Game->TradeLevel(Each.Name);
		List.AddSlot().Padding(4.f)
		[
			Plate(SNew(SBox).WidthOverride(300.f).MinDesiredHeight(120.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%s   %d"), Each.Name, Level), 16, Hue, true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f)
				[
					SNew(SBox).HeightOverride(9.f)[SNew(SProgressBar).Percent(Game->TradeProgress(Each.Name)).FillColorAndOpacity(Hue)]
				]
				+ SVerticalBox::Slot().AutoHeight()[Words(Each.Does, 11, Plain, true, 280.f)]
				+ SVerticalBox::Slot().AutoHeight()[Words(Each.Where, 10, Dim, false, 280.f)]
			], Well, Hue * 0.7f, 9.f, FMargin(12.f, 9.f), 2.f)
		];
	}
	Head(TEXT("Your tools"), TEXT("Better ones are made at the forge."));
	static const TCHAR* Tools[] = { TEXT("Pick"), TEXT("Hatchet"), TEXT("Sickle") };
	Ledger();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Ware(FString(), Tools[Index], Gold, FString::Printf(TEXT("Rank %d of %d"), Game->ToolRank(Index), Index == 2 ? 3 : 5), FString(), true, [] {});
	}
	Head(TEXT("Your best fish"), FString::Printf(TEXT("%d landed in all."), Game->Hero().Fished));
	Ledger();
	static const TCHAR* Ranks[] = { TEXT("Common"), TEXT("Uncommon"), TEXT("Rare"), TEXT("Wondrous") };
	static const TCHAR* Hues[] = { TEXT("D8C8A8"), TEXT("7DD08A"), TEXT("6AA8FF"), TEXT("FFB347") };
	for (const FAshenFish& Each : UAshenGame::FishKinds())
	{
		const int32 Best = Game->Hero().FishBest.FindRef(Each.Key);
		Ware(FString(), Best ? FString(Each.Name) : FString(TEXT("Not yet caught")), Best ? Hex(Hues[Each.Rank]) : Dim, FString::Printf(TEXT("%s, %d to %d cm"), Ranks[Each.Rank], Each.Least, Each.Most), Best ? FString::Printf(TEXT("%d cm"), Best) : FString(), Best > 0, [] {});
	}
}

void SAshenTrade::Refining()
{
	Verb = TEXT("Refine for");
	const FString Here = Tabs[Tab].Key;
	const bool bWood = Here == TEXT("Sawmill"), bHerb = Here == TEXT("Herb bench");
	const TCHAR* Trade = bWood ? TEXT("Logging") : bHerb ? TEXT("Herbalism") : TEXT("Mining");
	Say(FString::Printf(TEXT("Four of one rank make one of the next. %s %d. %s"), Trade, Game->TradeLevel(Trade), bWood ? TEXT("The saw takes the knots out and leaves the heart.") : bHerb ? TEXT("Dried, ground and bound with honey, plain flowers do the work of better ones.") : TEXT("The furnace burns off the dross.")));
	bool bAny = false;
	Ledger();
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		const FString Sort = Each.Sort();
		if (!(bWood ? Sort == TEXT("wood") : bHerb ? Sort.StartsWith(TEXT("herb")) : Sort == TEXT("metal")) || Each.Tier() >= 5 || Game->Have(Each.Key) <= 0)
		{
			continue;
		}
		bAny = true;
		const FName Key(Each.Key);
		const FString Trouble = Game->RefineTrouble(Key);
		Ware(FString(TEXT("Stuff/")) + Each.Key, Each.Name, FLinearColor(FColor::FromHex(Each.Colour)), Trouble.IsEmpty() ? FString::Printf(TEXT("Rank %d.  You have %d.  4 make 1 of rank %d"), Each.Tier(), Game->Have(Key), Each.Tier() + 1) : FString::Printf(TEXT("Rank %d.  %s"), Each.Tier(), *Trouble),
			FString::Printf(TEXT("%d Cinders"), Game->RefinePrice(Key)), Trouble.IsEmpty(), [this, Key] { Do([this, Key] { return Game->Refine(Key); }); });
	}
	if (!bAny)
	{
		Say(bWood ? TEXT("You have no timber. The woodlot is just there, by the fence.") : bHerb ? TEXT("You have no herbs. The beds are beside the bench.") : TEXT("You have no metal. The rock face is just there."));
	}
}

void SAshenTrade::Cooking()
{
	const FAshenCharacter& Who = Game->Hero();
	Say(Who.DishFloors > 0 ? FString::Printf(TEXT("Still warm from %s, for %d more floors. A new dish takes its place."), *[&Who]() -> FString { for (const FAshenDish& Each : UAshenGame::Dishes()) { if (Who.Dish == Each.Key) { return Each.Name; } } return TEXT("your last meal"); }(), Who.DishFloors)
		: FString::Printf(TEXT("One dish at a time, and it lasts you some floors. Cooking %d. Fish comes from any water; the rest from the market."), Game->TradeLevel(TEXT("Cooking"))));
	Ledger();
	for (const FAshenDish& Each : UAshenGame::Dishes())
	{
		const FString Trouble = Game->CookTrouble(Each);
		FString Needs;
		for (const TPair<FName, int32>& One : Each.Needs)
		{
			Needs += FString::Printf(TEXT("%s%s %d/%d"), Needs.IsEmpty() ? TEXT("") : TEXT(", "), *UAshenGame::LarderName(One.Key), Game->Larder(One.Key), One.Value);
		}
		const FName Key(Each.Key);
		Ware(FString(), Each.Name, Trouble.IsEmpty() ? Hex(TEXT("FFC070")) : Plain, UAshenGame::DishSays(Each) + TEXT("\n") + Needs, Game->TradeLevel(TEXT("Cooking")) < Each.Skill ? FString::Printf(TEXT("Cooking %d"), Each.Skill) : FString::Printf(TEXT("%d floors"), Each.Floors), Trouble.IsEmpty(),
			[this, Key] { Do([this, Key] { return Game->Cook(Key); }); }, FString(Each.Name) + TEXT("\n") + UAshenGame::DishSays(Each) + TEXT("\nNeeds: ") + Needs + (Trouble.IsEmpty() ? FString() : TEXT("\n") + Trouble));
	}
	Head(TEXT("In the larder"), TEXT("What you have for the pot."));
	SWrapBox& Has = Grid();
	bool bAny = false;
	for (const TPair<FName, int32>& Each : Who.Larder)
	{
		if (Each.Value > 0)
		{
			bAny = true;
			Has.AddSlot()[Chip(FString::Printf(TEXT("%s  %d"), *UAshenGame::LarderName(Each.Key), Each.Value), Hex(TEXT("E8C890")), false, true, [] {})];
		}
	}
	if (!bAny)
	{
		Has.AddSlot()[Words(TEXT("Nothing yet."), 11, Dim)];
	}
}

void SAshenTrade::Fishmonger()
{
	Say(TEXT("\"Bring me something wet. And if you want the big ones, look for where the water stirs.\""));
	SWrapBox& List = Grid();
	int32 All = 0;
	static const TCHAR* Hues[] = { TEXT("D8C8A8"), TEXT("7DD08A"), TEXT("6AA8FF"), TEXT("FFB347") };
	for (const FAshenFish& Each : UAshenGame::FishKinds())
	{
		const int32 Count = Game->Larder(Each.Key);
		All += Count * Game->FishPrice(Each.Key);
		if (Count > 0)
		{
			const FName Key(Each.Key);
			Ware(FString(), FString::Printf(TEXT("%s  %d"), Each.Name, Count), Hex(Hues[Each.Rank]), FString::Printf(TEXT("Your best: %d cm"), Game->Hero().FishBest.FindRef(Key)), FString::Printf(TEXT("Sell one: %d"), Game->FishPrice(Key)), true, [this, Key] { Do([this, Key] { return Game->SellFish(Key); }); });
		}
	}
	if (All > 0)
	{
		Ware(FString(), TEXT("The whole catch"), Gold, TEXT("Everything in the larder with fins"), FString::Printf(TEXT("Sell all: %d"), All), true, [this] { Do([this] { return Game->SellFish(NAME_None); }); });
	}
	else
	{
		List.AddSlot()[Words(TEXT("You have no fish. The pool is behind you."), 11, Dim)];
	}
	Head(TEXT("Tackle"), FString::Printf(TEXT("Bait on hand: %d"), Game->Hero().Bait));
	const int32 Price = Game->PantryPrice(TEXT("bait"));
	Ledger();
	Ware(FString(), TEXT("Glow-worm bait"), Hex(TEXT("8AF0C0")), TEXT("Better odds of a rare fish, for five bites"), FString::Printf(TEXT("%d Cinders"), Price), Game->Hero().Gold >= Price, [this] { Do([this] { return Game->BuyPantry(TEXT("bait")); }); });
}

void SAshenTrade::Stall()
{
	const FString Mine = Shop.ToString().RightChop(6);
	Say(TEXT("For the pot. Cook it at the court's fire, or at Hob's hearth in the tavern."));
	Ledger();
	for (const FAshenPantry& Each : UAshenGame::PantryKinds())
	{
		if (Mine == Each.Stall)
		{
			const FName Key(Each.Key);
			const int32 Price = Game->PantryPrice(Key);
			Ware(FString(), Each.Name, Hex(TEXT("FFD090")), FString::Printf(TEXT("You have %d"), Game->Larder(Key)), FString::Printf(TEXT("%d Cinders"), Price), Game->Hero().Gold >= Price, [this, Key] { Do([this, Key] { return Game->BuyPantry(Key); }); });
		}
	}
	Head(TEXT("What it goes into"), FString());
	Ledger();
	for (const FAshenDish& Each : UAshenGame::Dishes())
	{
		for (const TPair<FName, int32>& One : Each.Needs)
		{
			const FName Key = One.Key;
			if (UAshenGame::PantryKinds().ContainsByPredicate([&](const FAshenPantry& Thing) { return Key == Thing.Key && Mine == Thing.Stall; }))
			{
				Ware(FString(), Each.Name, Plain, UAshenGame::DishSays(Each), FString::Printf(TEXT("%d %s"), One.Value, *UAshenGame::LarderName(Key)), false, [] {});
				break;
			}
		}
	}
}

void SAshenTrade::Stores()
{
	Say(TEXT("Every metal, wood, leather, cloth and gem you carry. Salvage gear you find below, or buy more at the Guild Store in the Guildhall."));
	const TPair<const TCHAR*, const TCHAR*> Sorts[] = { { TEXT("metal"), TEXT("Metal") }, { TEXT("wood"), TEXT("Wood") }, { TEXT("leather"), TEXT("Leather") }, { TEXT("cloth"), TEXT("Cloth") }, { TEXT("gem"), TEXT("Gems") }, { TEXT("essence"), TEXT("Essences") }, { TEXT("elem"), TEXT("Elemental motes") }, { TEXT("part"), TEXT("Monster parts") }, { TEXT("trophy"), TEXT("Trophies") }, { TEXT("herb"), TEXT("Flowers") } };
	const TCHAR* Tiers[] = { TEXT(""), TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V") };
	Ledger();
	ColumnMid = TEXT("HAVE");
	ColumnPrice = TEXT("");
	for (const TPair<const TCHAR*, const TCHAR*>& Sort : Sorts)
	{
		for (const FAshenMaterial& Each : UAshenGame::Materials())
		{
			if (Each.Sort().StartsWith(Sort.Key) && Game->Have(Each.Key) > 0)
			{
				FLine& Mine = Ware(IconOf(FName(Each.Key)), Each.Name, Hex(Each.Colour), FString::Printf(TEXT("%s · tier %s"), Sort.Value, Tiers[FMath::Clamp(Each.Tier(), 0, 5)]), FString(), true, [] {}, Each.About);
				Mine.Mid = FString::FromInt(Game->Have(Each.Key));
				Mine.Kind = Sort.Value;
			}
		}
	}
	if (Lists[0].Lines.IsEmpty())
	{
		Say(TEXT("No crafting materials yet."));
	}
}
