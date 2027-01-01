#include "AshenFolio.h"
#include "AshenKin.h"
#include "AshenMeter.h"
#include "AshenGrip.h"
#include "AshenTree.h"
#include "AshenUiOptions.h"

#include "AshenFigure.h"
#include "AshenSave.h"
#include "AshenStyle.h"
#include "AshenVoice.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SToolTip.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FLinearColor Hex(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Color(FColor::FromHex(Code));
		Color.A = Alpha;
		return Color;
	}

	const FLinearColor Gold = Hex(TEXT("E8C070"));
	const FLinearColor Plain = Hex(TEXT("EFE6D2"));
	const FLinearColor Dim = Hex(TEXT("9A8C76"));
	const FLinearColor Good = Hex(TEXT("7CDE8A"));
	const FLinearColor Bad = Hex(TEXT("E8685C"));
	const FLinearColor Page = Hex(TEXT("24180F"));
	const FLinearColor Well = Hex(TEXT("1A1210"));
	const FLinearColor Line = Hex(TEXT("5A4128"));
	const FLinearColor Clear = FLinearColor::Transparent;

	FLinearColor RarityColor(int32 Rarity)
	{
		const TCHAR* Codes[] = { TEXT("BEB6A6"), TEXT("5C9CFF"), TEXT("E8C23C"), TEXT("FF8A2A") };
		return Hex(Codes[FMath::Clamp(Rarity, 0, 3)]);
	}

	/** The cover leather and ink of each class, as in the web game. */
	void ClassColors(FName HeroClass, FLinearColor& Leather, FLinearColor& Ink)
	{
		struct FCover { const TCHAR* Name; const TCHAR* Leather; const TCHAR* Ink; };
		const FCover Covers[] = { { TEXT("Warrior"), TEXT("4A2016"), TEXT("E8B070") }, { TEXT("Mage"), TEXT("1C2244"), TEXT("9EC4FF") },
			{ TEXT("Rogue"), TEXT("1A2622"), TEXT("9BE3C8") }, { TEXT("Paladin"), TEXT("3A3020"), TEXT("FFE7A0") },
			{ TEXT("Ranger"), TEXT("20301A"), TEXT("C8E8A0") }, { TEXT("Necromancer"), TEXT("1E1426"), TEXT("D0A0FF") },
			{ TEXT("Shaman"), TEXT("33241A"), TEXT("FFD0A0") } };
		Leather = Hex(Covers[0].Leather);
		Ink = Hex(Covers[0].Ink);
		for (const FCover& Cover : Covers)
		{
			if (HeroClass == Cover.Name)
			{
				Leather = Hex(Cover.Leather);
				Ink = Hex(Cover.Ink);
			}
		}
	}

	/** Seconds since it was first looked at. A long frame, such as opening the book is, counts as a short one. */
	struct FUnhurried
	{
		TSharedRef<FVector2d> Kept = MakeShared<FVector2d>(0.0, -1.0);
		float Gone() const
		{
			const double Now = FPlatformTime::Seconds();
			Kept->X += Kept->Y < 0.0 ? 0.0 : FMath::Min(Now - Kept->Y, 0.04);
			Kept->Y = Now;
			return static_cast<float>(Kept->X);
		}
	};

	/** What is written under the title on each one's cover. */
	const TCHAR* ClassMotto(FName HeroClass)
	{
		static const TMap<FName, const TCHAR*> All = { { TEXT("Warrior"), TEXT("Of Steel and Fury") }, { TEXT("Mage"), TEXT("Of Ash and Arcana") }, { TEXT("Rogue"), TEXT("Of Shadows Kept") }, { TEXT("Paladin"), TEXT("Of Oath and Ember") },
			{ TEXT("Ranger"), TEXT("Of Bow and Wild") }, { TEXT("Necromancer"), TEXT("Of Bone and Silence") }, { TEXT("Shaman"), TEXT("Of Spirit and Storm") } };
		const TCHAR* const* Found = All.Find(HeroClass);
		return Found ? *Found : TEXT("A Chronicle of the Ashen Descent");
	}

	/** How wide the card beside the tree is, inside its frame. */
	constexpr float CardWide = 232.f;

	FLinearColor ElementColor(const FString& Element)
	{
		struct FElement { const TCHAR* Name; const TCHAR* Code; };
		const FElement Elements[] = { { TEXT("Fire"), TEXT("FF6A2A") }, { TEXT("Ice"), TEXT("8FE3FF") }, { TEXT("Water"), TEXT("2F8CFF") },
			{ TEXT("Lightning"), TEXT("FFEE55") }, { TEXT("Earth"), TEXT("B08A54") }, { TEXT("Wind"), TEXT("BFEEE0") },
			{ TEXT("Blade"), TEXT("E8E8E8") }, { TEXT("Arcane"), TEXT("6AB0FF") }, { TEXT("Shadow"), TEXT("A070D0") },
			{ TEXT("Primal"), TEXT("FF7A2A") }, { TEXT("Holy"), TEXT("FFE9A0") }, { TEXT("Nature"), TEXT("8BD17C") }, { TEXT("Death"), TEXT("B06AE0") } };
		for (const FElement& Each : Elements)
		{
			if (Element == Each.Name)
			{
				return Hex(Each.Code);
			}
		}
		return Plain;
	}

	/** The picture of a piece of gear is filed under its name, without spaces or marks. */
	FString ItemPicture(const FAshenItem& Item)
	{
		FString Key;
		for (const TCHAR Letter : Item.Name)
		{
			if (FChar::IsAlnum(Letter))
			{
				Key.AppendChar(Letter);
			}
		}
		return TEXT("Items/") + Key;
	}

	/** Named pieces have pictures of their own; the rest go by their shape. */
	FString PictureOf(const FAshenItem& Item)
	{
		if (!Item.Relic.IsNone() && !Item.Relic.ToString().StartsWith(TEXT("R_")))
		{
			return TEXT("Raids/") + Item.Relic.ToString();
		}
		const FString Own = ItemPicture(Item), File = Own.Mid(6);
		if (LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), *Own, *File), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Own;
		}
		FAshenItem Shape;
		Shape.Name = Item.Base;
		return ItemPicture(Shape);
	}

	struct FStat { const TCHAR* Name; float FAshenItem::* Value; bool bPercent; };
	const FStat Stats[] = { { TEXT("Damage"), &FAshenItem::Damage, true }, { TEXT("Health"), &FAshenItem::Health, false },
		{ TEXT("Mana"), &FAshenItem::Mana, false }, { TEXT("Armor"), &FAshenItem::Armor, true }, { TEXT("Crit"), &FAshenItem::Crit, true },
		{ TEXT("Speed"), &FAshenItem::Speed, true } };

}

void SAshenFolio::Construct(const FArguments& Args)
{
	Game = Args._Game;
	Chapter = Args._Chapter;
	bInTown = Args._InTown;
	Mirror = Args._Mirror;
	OnClose = Args._OnClose;
	OnChanged = Args._OnChanged;

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
		.Padding(24.f)
		[
			// The book keeps its shape and shrinks or grows to fit the screen.
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			[
				SAssignNew(Root, SBox).WidthOverride(1180.f).HeightOverride(740.f)
			]
		]
	];
	Rebuild();
}

FReply SAshenFolio::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	TOptional<EAshenChapter> Asked;
	if (Key == EKeys::C) Asked = EAshenChapter::Character;
	else if (Key == EKeys::B || Key == EKeys::I || Key == EKeys::Tab) Asked = EAshenChapter::Satchel;
	else if (Key == EKeys::K) Asked = EAshenChapter::Skills;
	else if (Key == EKeys::J) Asked = EAshenChapter::Contracts;

	if (Key == EKeys::LeftBracket || Key == EKeys::PageUp || Key == EKeys::RightBracket || Key == EKeys::PageDown)
	{
		StepChapter(Key == EKeys::LeftBracket || Key == EKeys::PageUp ? -1 : 1);
		return FReply::Handled();
	}
	if (Key == EKeys::R || (Asked.IsSet() && Asked.GetValue() == Chapter))
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	if (Asked.IsSet())
	{
		Chapter = Asked.GetValue();
		PickedBag = PickedWorn = INDEX_NONE;
		Rebuild();
		return FReply::Handled();
	}
	if (Chapter == EAshenChapter::Satchel)
	{
		// As the tabs are numbered.
		static const TPair<FKey, int32> Tabs[] = { { EKeys::One, 0 }, { EKeys::Two, 1 }, { EKeys::Three, 2 }, { EKeys::Four, 4 }, { EKeys::Five, 3 } };
		for (const TPair<FKey, int32>& Each : Tabs)
		{
			if (Key == Each.Key)
			{
				BagTab = Each.Value;
				bSelecting = false;
				Ticked.Reset();
				Rebuild();
				return FReply::Handled();
			}
		}
	}
	return FReply::Unhandled();
}

void SAshenFolio::StepChapter(int32 By)
{
	// Five are written.
	Chapter = static_cast<EAshenChapter>((static_cast<int32>(Chapter) + By + 5) % 5);
	PickedBag = PickedWorn = INDEX_NONE;
	Rebuild();
}

TSharedRef<SWidget> SAshenFolio::Spine()
{
	TSharedRef<SVerticalBox> Stitches = SNew(SVerticalBox);
	for (int32 Index = 0; Index < 24; ++Index)
	{
		Stitches->AddSlot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(2.f).HeightOverride(13.f)[SNew(SImage).Image(Box(Hex(TEXT("D8B06A"), 0.7f), Clear, 1.f, 0.f))]];
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 3.f)[SNew(SBox).WidthOverride(2.f)[SNew(SImage).Image(Box(Hex(TEXT("B7A684"), 0.55f), Clear, 0.f, 0.f))]]
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(10.f)[SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(Box(Hex(TEXT("100804")), Hex(TEXT("B8893C")), 3.f, 1.f))]
			+ SOverlay::Slot().Padding(0.f, 8.f)[Stitches]]]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 3.f)[SNew(SBox).WidthOverride(2.f)[SNew(SImage).Image(Box(Hex(TEXT("B7A684"), 0.55f), Clear, 0.f, 0.f))]];
}

TSharedRef<SWidget> SAshenFolio::FrontCover()
{
	const FAshenCharacter& Who = Game->Hero();
	FLinearColor Leather, Ink;
	ClassColors(Who.HeroClass, Leather, Ink);
	const FLinearColor Gilt = Hex(TEXT("B8893C"));
	TSharedRef<SOverlay> Face = SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(Box(Leather, Hex(TEXT("6E4A1E")), 14.f, 3.f))]
		+ SOverlay::Slot().Padding(16.f)[SNew(SImage).Image(Box(Leather * 0.72f, Gilt, 10.f, 2.f))]
		+ SOverlay::Slot().Padding(26.f)[SNew(SImage).Image(Box(Leather, Ink * 0.45f, 8.f, 1.f))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture(TEXT("Emblems/") + Who.HeroClass.ToString(), 168.f)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 2.f)[Words(TEXT("THE ASHEN FOLIO"), 12, Ink * 0.8f, true)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("The ") + AshenStyle::Said(Who.HeroClass), 34, Ink, true)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(ClassMotto(Who.HeroClass), 14, FMath::Lerp(Ink, FLinearColor::White, 0.25f))]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 10.f, 0.f, 0.f)[Words(FString::Printf(TEXT("%s  ·  Level %d"), *Game->Path().DisplayName, Who.Level), 12, Ink * 0.8f, true)],
				Leather * 0.6f, Ink * 0.7f, 10.f, FMargin(52.f, 30.f), 2.f)
		];
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		Face->AddSlot().HAlign(Corner % 2 ? HAlign_Right : HAlign_Left).VAlign(Corner / 2 ? VAlign_Bottom : VAlign_Top).Padding(6.f)
		[
			SNew(SBox).WidthOverride(46.f).HeightOverride(46.f)[SNew(SImage).Image(Box(Gilt, Hex(TEXT("F0CE80")), 12.f, 2.f))]
		];
	}
	// It swings open on the spine, darkening as it goes.
	const FUnhurried Clock;
	auto Open = [Clock] { const float U = FMath::Clamp((Clock.Gone() - 0.42f) / 0.55f, 0.f, 1.f); return U * U * (3.f - 2.f * U); };
	Face->SetRenderTransformPivot(FVector2D(0.0, 0.5));
	Face->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([Open]() -> TOptional<FSlateRenderTransform> { const float U = Open(); return FSlateRenderTransform(FScale2f(FMath::Max(FMath::Cos(U * UE_HALF_PI), 0.001f), 1.f + 0.05f * FMath::Sin(U * UE_PI))); }));
	TSharedRef<SWidget> Whole = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(0.f)
		.ColorAndOpacity_Lambda([Open] { const float L = 1.f - 0.62f * Open(); return FLinearColor(L, L, L, 1.f); })[Face];
	Whole->SetVisibility(TAttribute<EVisibility>::CreateLambda([Open] { return Open() >= 1.f ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }));
	return Whole;
}

const FSlateBrush* SAshenFolio::Box(const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float Border)
{
	const FString Key = FString::Printf(TEXT("%s|%s|%.1f|%.1f"), *Fill.ToString(), *Edge.ToString(), Radius, Border);
	TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(Key);
	if (!Brush.IsValid())
	{
		Brush = MakeShared<FSlateRoundedBoxBrush>(Fill, Radius, Edge, Border);
	}
	return Brush.Get();
}

TSharedRef<SWidget> SAshenFolio::Plate(TSharedRef<SWidget> Inside, const FLinearColor& Fill, const FLinearColor& Edge, float Radius,
	FMargin Padding, float Border)
{
	return SNew(SBorder).BorderImage(Box(Fill, Edge, Radius, Border)).Padding(Padding)[Inside];
}

TSharedRef<SWidget> SAshenFolio::Words(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold, float Wrap)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Text))
		.Font(AshenStyle::Font(Text, bBold, Size))
		.ColorAndOpacity(Color)
		.WrapTextAt(Wrap);
}

TSharedRef<SWidget> SAshenFolio::Picture(const FString& Asset, float Side, float Bright)
{
	TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(Asset);
	if (!Brush.IsValid())
	{
		Brush = MakeShared<FSlateBrush>();
		Brush->ImageSize = FVector2D(64.0, 64.0);
		Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
		FString Folder, Name = Asset;
		Asset.Split(TEXT("/"), &Folder, &Name, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		const FString Path = FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), *Asset, *Name);
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Textures.Emplace(Texture);
			Brush->SetResourceObject(Texture);
			Brush->DrawAs = ESlateBrushDrawType::Image;
		}
	}
	return SNew(SBox).WidthOverride(Side).HeightOverride(Side)
		[
			SNew(SImage).Image(Brush.Get()).ColorAndOpacity(FLinearColor(Bright, Bright, Bright))
		];
}

TSharedRef<SWidget> SAshenFolio::Press(TSharedRef<SWidget> Inside, TFunction<void()> Action, TSharedPtr<IToolTip> Tip)
{
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(FMargin(0.f))
		.IsFocusable(false)
		.Cursor(EMouseCursor::Hand)
		.OnClicked_Lambda([Action]
		{
			Action();
			return FReply::Handled();
		})
		[
			Inside
		];
	if (Tip.IsValid() && PickedBag == INDEX_NONE && PickedWorn == INDEX_NONE)
	{
		Button->SetToolTip(Tip);
	}
	return Button;
}

void SAshenFolio::Rebuild()
{
	if (!Game.IsValid())
	{
		return;
	}
	FLinearColor Leather, Ink;
	ClassColors(Game->Hero().HeroClass, Leather, Ink);

	const TCHAR* Titles[] = { TEXT("Character"), TEXT("Satchel"), TEXT("Skills"), TEXT("Contracts"), TEXT("Bestiary") };
	const TCHAR* Numbers[] = { TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V") };
	const int32 Open = static_cast<int32>(Chapter);
	TSharedRef<SWidget> Body = Chapter == EAshenChapter::Character ? CharacterPage()
		: Chapter == EAshenChapter::Satchel ? SatchelPage() : Chapter == EAshenChapter::Contracts ? ContractsPage() : Chapter == EAshenChapter::Bestiary ? BestiaryPage() : SkillsPage();

	// Bound in its class's own leather.
	const FLinearColor Cover = Leather;
	const FLinearColor Gilt = Hex(TEXT("B8893C"));
	auto Ornament = [this, Gilt]() { return Words(TEXT("◆"), 9, Gilt); };
	auto Rule = [this, Gilt]() { return SNew(SBox).HeightOverride(1.5f)[SNew(SImage).Image(Box(Gilt, Clear, 0.f, 0.f))]; };
	TSharedRef<SWidget> Heading = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).HAlign(HAlign_Right).Padding(0.f, 0.f, 22.f, 0.f)[Ornament()]
			+ SHorizontalBox::Slot().AutoWidth()[Words(Chapter == EAshenChapter::Satchel ? TEXT("Bag") : Titles[Open], 23, Plain, true)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).HAlign(HAlign_Left).Padding(22.f, 0.f, 0.f, 0.f)[Ornament()]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Press(Plate(Words(TEXT("✕"), 13, Gold, true), Well, Gilt, 14.f, FMargin(11.f, 6.f), 2.f), [this] { OnClose.ExecuteIfBound(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Rule()]
			+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f)[Words(TEXT("◇  ·  ◆  ·  ◇"), 8, Gilt)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Rule()]
		];

	TSharedRef<SWidget> Leaf = Plate(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[Heading]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()[Body]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left)[Press(Words(FString(TEXT("‹  ")) + Titles[(Open + 4) % 5], 11, Gold, true), [this] { StepChapter(-1); })]
			+ SOverlay::Slot().HAlign(HAlign_Center)[Words(FString::Printf(TEXT("❦  Chapter %s · %s  ❦"), Numbers[Open], Titles[Open]), 10, Dim)]
			+ SOverlay::Slot().HAlign(HAlign_Right)[Press(Words(FString(Titles[(Open + 1) % 5]) + TEXT("  ›"), 11, Gold, true), [this] { StepChapter(1); })]
		],
		Page, Line, 6.f, FMargin(18.f, 12.f));
	TSharedRef<SOverlay> Leaves = SNew(SOverlay);
	const bool bTurns = LastLeaf.IsValid() && LastChapter != Open && AshenUi::Choices().bPages;
	if (!bTurns)
	{
		Leaves->AddSlot()[Leaf];
	}
	else
	{
		// Forward, the old leaf lifts and folds away to the spine over the new one; backward, the chosen leaf comes over from the spine and covers the old.
		const bool bForward = Open > LastChapter;
		TSharedRef<SWidget> Old = LastLeaf.ToSharedRef();
		if (const TSharedPtr<SWidget> Held = Old->GetParentWidget())
		{
			if (Held->GetType() == TEXT("SOverlay"))
			{
				StaticCastSharedPtr<SOverlay>(Held)->RemoveSlot(Old);
			}
			else if (Held->GetType() == TEXT("SBorder"))
			{
				StaticCastSharedPtr<SBorder>(Held)->ClearContent();
			}
		}
		const FUnhurried Clock;
		auto Gone = [Clock] { const float U = FMath::Clamp(Clock.Gone() / 0.46f, 0.f, 1.f); return U * U * (3.f - 2.f * U); };
		TSharedRef<SWidget> Over = bForward ? Old : Leaf, Under = bForward ? Leaf : Old;
		auto Bend = [Gone, bForward]() -> TOptional<FSlateRenderTransform>
		{
			const float U = bForward ? Gone() : 1.f - Gone(), Lift = FMath::Sin(U * UE_PI);
			return FSlateRenderTransform(FScale2f(FMath::Max(FMath::Cos(U * UE_HALF_PI), 0.001f), 1.f + 0.035f * Lift));
		};
		TSharedRef<SWidget> Turning = SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(0.f)
			.ColorAndOpacity_Lambda([Gone, bForward] { const float U = bForward ? Gone() : 1.f - Gone(), L = 1.f - 0.45f * U; return FLinearColor(L, L, L, 1.f); })[Over];
		Turning->SetRenderTransformPivot(FVector2D(0.0, 0.5));
		Turning->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda(Bend));
		Leaves->AddSlot()[Under];
		Leaves->AddSlot()
		[
			// The shadow the leaf throws on the page below it.
			SNew(SImage).Image(Box(FLinearColor::Black, Clear, 6.f, 0.f)).ColorAndOpacity_Lambda([Gone] { return FLinearColor(0.f, 0.f, 0.f, 0.5f * FMath::Sin(Gone() * UE_PI)); }).Visibility(EVisibility::HitTestInvisible)
		];
		Leaves->AddSlot()[Turning];
		Old->SetVisibility(TAttribute<EVisibility>::CreateLambda([Gone] { return Gone() >= 1.f ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }));
		AshenVoice::Play(Game.Get(), TEXT("page"), 0.7f);
	}
	LastLeaf = Leaf;
	LastChapter = Open;

	TSharedRef<SOverlay> Book = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			Plate(Plate(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(286.f)[Plate(Contents(), Page, Line, 6.f, FMargin(8.f, 10.f))]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
				[
					Spine()
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					Leaves
				],
				Cover, Gilt, 8.f, FMargin(9.f), 2.f),
				Hex(TEXT("2A1009")), Hex(TEXT("6E4A1E")), 14.f, FMargin(5.f), 2.f)
		];
	// Gilt corner pieces.
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		Book->AddSlot()
			.HAlign(Corner % 2 ? HAlign_Right : HAlign_Left)
			.VAlign(Corner / 2 ? VAlign_Bottom : VAlign_Top)
		[
			SNew(SBox).WidthOverride(26.f).HeightOverride(26.f).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SImage).Image(Box(Gilt, Hex(TEXT("F0CE80")), 9.f, 2.f))
			]
		];
	}
	if (PickedBag != INDEX_NONE || PickedWorn != INDEX_NONE)
	{
		Book->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Popup()];
	}
	if (bOpening)
	{
		bOpening = false;
		if (AshenUi::Choices().bPages)
		{
			Book->AddSlot()[FrontCover()];
		}
	}
	Root->SetContent(Book);
}

TSharedRef<SWidget> SAshenFolio::Contents()
{
	const FAshenCharacter& Who = Game->Hero();
	FLinearColor Leather, Ink;
	ClassColors(Who.HeroClass, Leather, Ink);

	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	List->AddSlot().AutoHeight().Padding(4.f, 4.f, 4.f, 12.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Picture(TEXT("Emblems/") + Who.HeroClass.ToString(), 66.f)
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(AshenStyle::Said(Who.HeroClass), 18, Gold, true)]
			+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%s · Lv %d"), *Game->Path().DisplayName, Who.Level), 11, Plain)]
			+ SVerticalBox::Slot().AutoHeight()
			[
				Words(FString::Join(Game->Path().Elements, TEXT(" & ")), 11,
					Game->Path().Elements.Num() ? ElementColor(Game->Path().Elements[0]) : Ink, true)
			]
			+ SVerticalBox::Slot().AutoHeight()[Words(Who.Name, 10, Ink)]
		]
	];
	List->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 6.f)[Words(TEXT("—  CONTENTS  —"), 11, Gold, true)];

	int32 Met = 0;
	for (const TPair<FName, int32>& Each : Who.Slain)
	{
		// The kinds themselves, not their trades or elements.
		Met += Each.Value > 0 && AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Each.Key).DisplayName.Len() ? 1 : 0;
	}
	struct FEntry { const TCHAR* Number; const TCHAR* Name; const TCHAR* About; FString Count; };
	const FEntry Entries[] = {
		{ TEXT("I"), TEXT("Character"), TEXT("Arms, armour and attributes"), FString() },
		{ TEXT("II"), TEXT("Satchel"), TEXT("Carried goods and materials"), FString::Printf(TEXT("%d/%d"), Who.Bag.Num(), Game->BagSpace()) },
		{ TEXT("III"), TEXT("Skills"), TEXT("Talents, spells and the tree"), Who.SkillPoints > 0 ? FString::Printf(TEXT("+%d"), Who.SkillPoints) : FString() },
		{ TEXT("IV"), TEXT("Contracts"), TEXT("Quests taken and guild standing"), FString::Printf(TEXT("%d/%d"), Who.Quests.Num(), Game->QuestPlaces()) },
		{ TEXT("V"), TEXT("Bestiary"), TEXT("What you have met below"), FString::FromInt(Met) },
		{ TEXT("VI"), TEXT("Fellowship"), TEXT("To be written with friends"), FString() } };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Entries); ++Index)
	{
		const FEntry& Entry = Entries[Index];
		const bool bBuilt = Index < 5;
		const bool bOpen = Index == static_cast<int32>(Chapter);
		TSharedRef<SWidget> Row = Plate(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(30.f)[Words(Entry.Number, 12, bBuilt ? Gold : Dim, true)]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(Entry.Name, 14, bBuilt ? Plain : Dim, true)]
				+ SVerticalBox::Slot().AutoHeight()[Words(Entry.About, 9, Dim)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Words(Entry.Count, 10, Gold, true)
			],
			bOpen ? Hex(TEXT("4A2E12"), 0.85f) : Clear, bOpen ? Gold : Clear, 8.f, FMargin(8.f, 7.f));
		if (bOpen)
		{
			Row = SNew(SOverlay)
				+ SOverlay::Slot()[Row]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, 0.f, 4.f, 0.f)
				[
					SNew(SBox).WidthOverride(8.f).HeightOverride(26.f)[SNew(SImage).Image(Box(Hex(TEXT("A82A1E")), Clear, 1.f, 0.f))]
				];
		}
		List->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			bBuilt ? Press(Row, [this, Index]
			{
				Chapter = static_cast<EAshenChapter>(Index);
				PickedBag = PickedWorn = INDEX_NONE;
				Rebuild();
			}) : Row
		];
	}
	List->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
	List->AddSlot().AutoHeight().Padding(6.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[Words(FString::Printf(TEXT("%dc"), Who.Gold), 12, Gold, true)]
		+ SHorizontalBox::Slot().AutoWidth()[Words(FString::Printf(TEXT("Deepest floor %d"), Who.DeepestFloor), 11, Ink)]
	];
	return List;
}

TSharedRef<SWidget> SAshenFolio::GearSlot(const FString& Label, const FAshenItem* Item, int32 WornIndex)
{
	TSharedRef<SWidget> Inside = Item
		? StaticCastSharedRef<SWidget>(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture(PictureOf(*Item), 48.f)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Label, 8, Plain)])
		: StaticCastSharedRef<SWidget>(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Label, 9, Dim)]);

	TSharedRef<SWidget> Cell = SNew(SBox).WidthOverride(76.f).HeightOverride(72.f)
		[
			Plate(Inside, Well, Item ? RarityColor(Item->Rarity) : Line, 8.f, FMargin(2.f))
		];
	if (!Item)
	{
		return Cell;
	}
	TSharedRef<SToolTip> Tip = SNew(SToolTip).BorderImage(Box(Well, Gold, 8.f, 1.5f))[ItemCard(*Item, false)];
	return Press(Cell, [this, WornIndex]
	{
		PickedWorn = WornIndex;
		PickedBag = INDEX_NONE;
		Rebuild();
	}, Tip);
}

TSharedRef<SWidget> SAshenFolio::EmberSlot()
{
	const bool bLit = Game->Hero().bEmber;
	const FLinearColor Hue = bLit ? Hex(TEXT("FF9A3A")) : Hex(TEXT("4A4038"));
	TSharedRef<SWidget> Cell = SNew(SBox).WidthOverride(76.f).HeightOverride(72.f)
		[
			Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture(TEXT("Stuff/ember"), 48.f, bLit ? 1.f : 0.25f)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("Trinket"), 8, Plain)], Well, Hue, 8.f, FMargin(2.f))
		];
	Cell->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Hue, 8.f, 1.5f))
		[
			Words(FString(bLit ? TEXT("The Last Ember\nUnique trinket\n\nWhen you fall with no Phoenix Feather left, it burns out and you rise where you fell, whole again.") : TEXT("The Last Ember (burnt out)\nUnique trinket\n\nIt has been spent."))
				+ TEXT("\n\nYou can carry only one. Another can only be lit at the Rekindling Table, in the Apothecary of Mirefen (floor 60) and of every other town after it."), 11, Plain, false, 320.f)
		]);
	return Cell;
}

TSharedRef<SWidget> SAshenFolio::CharacterPage()
{
	const FAshenCharacter& Who = Game->Hero();
	// Which is for the second of two alike, such as the second ring.
	auto Slot = [this, &Who](const FString& Label, FName Kind, int32 Which = 0)
	{
		const FAshenItem* Item = nullptr;
		for (const FAshenItem& Worn : Who.Worn)
		{
			if (Worn.Slot == Kind && Which-- == 0)
			{
				Item = &Worn;
				break;
			}
		}
		return GearSlot(Label, Item, Item ? static_cast<int32>(Item - Who.Worn.GetData()) : INDEX_NONE);
	};
	auto Column = [](std::initializer_list<TSharedRef<SWidget>> Cells)
	{
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		for (const TSharedRef<SWidget>& Cell : Cells)
		{
			Box->AddSlot().AutoHeight().Padding(0.f, 3.f)[Cell];
		}
		return Box;
	};

	const FAshenItem* Weapon = Game->WornIn(TEXT("Weapon"));
	auto Look = [this](const TCHAR* Name, float To)
	{
		return Press(Plate(Words(Name, 9, Gold, true), Well, Line, 6.f, FMargin(8.f, 3.f)), [this, To]
		{
			if (Mirror.IsValid())
			{
				Mirror->SetNear(To);
			}
		});
	};
	TSharedRef<SWidget> Figure = Plate(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SAshenFigure).Mirror(Mirror.Get())]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[Look(TEXT("Whole"), 0.f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[Look(TEXT("Chest"), 0.55f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[Look(TEXT("Face"), 1.f)]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 0.f)[Words(Who.Name, 14, Gold, true)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(FString::Printf(TEXT("Level %d %s"), Who.Level, *Game->Path().DisplayName), 10, Plain)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("Drag to turn, wheel to come nearer"), 8, Dim)],
		Hex(TEXT("060403")), Hex(TEXT("B8893C")), 8.f, FMargin(4.f), 2.f);

	TSharedRef<SVerticalBox> Gear = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Column({ Slot(TEXT("Head"), TEXT("Helm")), Slot(TEXT("Shoulder"), TEXT("Shoulder")), Slot(TEXT("Amulet"), TEXT("Amulet")),
					Slot(TEXT("Cape"), TEXT("Cape")), Slot(TEXT("Chest"), TEXT("Armor")) })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 3.f)
			[
				SNew(SBox).WidthOverride(236.f)[Figure]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Column({ Slot(TEXT("Hands"), TEXT("Hands")), Slot(TEXT("Ring"), TEXT("Ring")), Slot(TEXT("Ring"), TEXT("Ring"), 1),
					Slot(TEXT("Legs"), TEXT("Legs")), Slot(TEXT("Feet"), TEXT("Feet")) })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[Slot(TEXT("Weapon"), TEXT("Weapon"))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[Slot(Weapon && Weapon->IsTwoHanded() ? TEXT("Two-handed") : TEXT("Offhand"), TEXT("Offhand"))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[Slot(TEXT("Magic Bag"), NAME_None)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[EmberSlot()]
		];

	const FAshenTotals Totals = Game->Totals();
	TSharedRef<SVerticalBox> Numbers = SNew(SVerticalBox);
	auto Heading = [this, &Numbers](const TCHAR* Text)
	{
		Numbers->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)[Words(Text, 14, Gold, true)];
	};
	auto Number = [this, &Numbers](const TCHAR* Name, const FString& Value)
	{
		Numbers->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Name, 11, Plain)]
			+ SHorizontalBox::Slot().AutoWidth()[Words(Value, 11, Plain, true)]
		];
	};
	Heading(TEXT("Combat"));
	Number(TEXT("Health"), FString::Printf(TEXT("%.0f"), (Game->BaseHealth() + Totals.Health) * FAshenMeter::Told));
	Number(TEXT("Mana"), FString::Printf(TEXT("%.0f"), Game->BaseMana() + Totals.Mana));
	Number(TEXT("Damage"), FString::Printf(TEXT("+%.0f%%"), Totals.Damage));
	Number(TEXT("Armor"), FString::Printf(TEXT("%.0f%%"), Totals.Armor));
	Number(TEXT("Crit"), FString::Printf(TEXT("%.0f%%"), Totals.Crit));
	Number(TEXT("Critical damage"), FString::Printf(TEXT("+%.0f%%"), 100.f + Totals.CritDamage));
	Number(TEXT("Cooldowns"), FString::Printf(TEXT("-%.0f%%"), Totals.CooldownCut));
	Number(TEXT("Move speed"), FString::Printf(TEXT("+%.0f%%"), Totals.Speed));
	Heading(TEXT("Attributes"));
	const FAshenAttributes Attribute = Game->Attributes();
	const TCHAR* AttributeNames[] = { TEXT("Strength"), TEXT("Dexterity"), TEXT("Vitality"), TEXT("Energy"), TEXT("Luck") };
	const TCHAR* Gives[] = { TEXT("damage, and a little health and armor"), TEXT("speed"), TEXT("health and armor"), TEXT("mana and shorter cooldowns"), TEXT("critical blows and finer finds") };
	const TCHAR* Hues[] = { TEXT("E8653A"), TEXT("62D65A"), TEXT("F0B040"), TEXT("5A8CFF"), TEXT("C870FF") };
	for (int32 Index = 0; Index < 5; ++Index)
	{
		Numbers->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 1.f, 7.f, 1.f)[SNew(SBox).WidthOverride(3.f)[SNew(SImage).Image(Box(Hex(Hues[Index]), Clear, 1.f, 0.f))]]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(AttributeNames[Index], 11, Hex(Hues[Index]), true)]
				+ SVerticalBox::Slot().AutoHeight()[Words(Gives[Index], 8, Dim)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(FString::FromInt(Attribute.Value[Index]), 13, Plain, true)]
		];
	}
	Numbers->AddSlot().AutoHeight().Padding(0.f, 2.f)[Words(TEXT("They grow by themselves with every level."), 9, Dim)];
	Numbers->AddSlot().AutoHeight().Padding(0.f, 4.f)
	[
		Words(FString::Printf(TEXT("Level %d   %d / %d experience"), Who.Level, Who.Experience, UAshenGame::ExperienceFor(FMath::Max(Who.Level, 1))), 10, Gold, true)
	];
	Heading(TEXT("Skill bar"));
	TSharedRef<SWrapBox> Bar = SNew(SWrapBox).PreferredSize(230.f);
	for (int32 Index = 0; Index < Who.Bar.Num(); ++Index)
	{
		Bar->AddSlot().Padding(0.f, 0.f, 6.f, 4.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Picture(TEXT("Skills/") + Who.Bar[Index].ToString(), 38.f)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(FString::FromInt((Index + 1) % 10), 9, Gold, true)]
		];
	}
	Numbers->AddSlot().AutoHeight()[Bar];

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[Gear]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(24.f, 0.f, 8.f, 0.f)[Numbers];
}

TSharedRef<SWidget> SAshenFolio::ItemCard(const FAshenItem& Item, bool bCompare)
{
	const TCHAR* Rarities[] = { TEXT("Common"), TEXT("Magic"), TEXT("Rare"), TEXT("Legendary") };
	TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
	auto Add = [this, &Card](const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false)
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 1.f)[Words(Text, Size, Color, bBold, 300.f)];
	};
	Add(Item.Name, 14, RarityColor(Item.Rarity), true);
	Add(FString::Printf(TEXT("%s %s%s"), Rarities[FMath::Clamp(Item.Rarity, 0, 3)], *Item.SlotName(),
		Item.IsTwoHanded() ? TEXT("  -  two-handed") : TEXT("")), 10, Dim);
	if (Item.Base != Item.Name)
	{
		Add(Item.Base, 10, Dim);
	}
	Add(Item.WhoCanUse(), 10, Item.UsableBy(Game->Hero().HeroClass) ? Dim : Bad);
	for (const FStat& Stat : Stats)
	{
		if (Item.*Stat.Value > 0.f)
		{
			Add(FString::Printf(TEXT("+%.0f%s %s"), Item.*Stat.Value * (Stat.Value == &FAshenItem::Health ? FAshenMeter::Told : 1.f), Stat.bPercent ? TEXT("%") : TEXT(""), Stat.Name), 11, Plain, true);
		}
	}
	const FString Why = bCompare ? Game->CannotEquip(Item) : FString();
	if (!Why.IsEmpty() && Why != Item.WhoCanUse())
	{
		Add(Why, 10, Bad);
	}
	const FAshenItem* Worn = bCompare ? Game->Displaced(Item) : nullptr;
	if (Worn)
	{
		Add(TEXT("Compared with worn: ") + Worn->Name, 10, Dim);
		for (const FStat& Stat : Stats)
		{
			const float Change = Item.*Stat.Value - Worn->*Stat.Value;
			if (!FMath::IsNearlyZero(Change))
			{
				Add(FString::Printf(TEXT("%+.0f%s %s"), Change * (Stat.Value == &FAshenItem::Health ? FAshenMeter::Told : 1.f), Stat.bPercent ? TEXT("%") : TEXT(""), Stat.Name), 11, Change > 0.f ? Good : Bad, true);
			}
		}
	}
	if (Item.Cooldown > 0.f)
	{
		Add(FString::Printf(TEXT("+%.0f%% Cooldown reduction"), Item.Cooldown), 11, Plain, true);
	}
	for (const TPair<FName, float>& Each : Item.Effects)
	{
		Add(FString::Printf(TEXT("%.0f%% %s"), Each.Value, *UAshenGame::EffectName(Each.Key)), 11, Hex(TEXT("FFB070")), true);
	}
	if (Item.CrystalGrade > 0)
	{
		Add(FString::Printf(TEXT("◆ %s Crystal, grade %d"), *AshenStyle::Said(Item.Crystal), Item.CrystalGrade), 10, ElementColor(Item.Crystal.ToString()), true);
	}
	if (!Item.Enchant.IsNone())
	{
		Add(FString::Printf(TEXT("✦ Enchanted with %s"), *AshenStyle::Said(Item.Enchant)), 10, ElementColor(Item.Enchant.ToString()), true);
	}
	if (!Item.Set.IsNone())
	{
		for (const FString& Text : Game->SetLines(Item.Set))
		{
			Add(Text, 10, Text.StartsWith(TEXT("✔")) ? Good : Dim, false);
		}
	}
	Add(FString::Printf(TEXT("Durability %.0f / %.0f%s"), FMath::Max(Item.Durability() - Item.Worn, 0.f), Item.Durability(), Item.IsBroken() ? TEXT("  (broken: gives nothing)") : TEXT("")), 9, Item.IsBroken() ? Bad : Dim);
	Add(FString::Printf(TEXT("Worth %dc when sold"), FMath::Max(1, Item.Price / 4)), 10, Gold);
	TSharedRef<SHorizontalBox> Yields = SNew(SHorizontalBox);
	FString Yield;
	for (const TPair<FName, int32>& Each : Game->SalvageYield(Item))
	{
		const FAshenMaterial* Material = UAshenGame::Materials().FindByPredicate([&Each](const FAshenMaterial& M) { return Each.Key == M.Key; });
		Yield += FString::Printf(TEXT("%s%d %s"), Yield.IsEmpty() ? TEXT("") : TEXT(", "), Each.Value, Material ? Material->Name : *Each.Key.ToString());
		Yields->AddSlot().AutoWidth().Padding(0.f, 2.f, 2.f, 2.f)[Picture(TEXT("Stuff/") + Each.Key.ToString(), 24.f)];
		Yields->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 9.f, 0.f)[Words(FString::Printf(TEXT("x%d"), Each.Value), 9, Plain, true)];
	}
	Add(TEXT("Salvages into ") + Yield, 9, Dim);
	Card->AddSlot().AutoHeight()[Yields];
	if (Item.Locked)
	{
		Add(TEXT("Locked: cannot be sold, salvaged or discarded"), 10, Gold);
	}
	return Card;
}

TSharedRef<SWidget> SAshenFolio::Popup()
{
	const FAshenCharacter& Who = Game->Hero();
	const bool bFromBag = PickedBag != INDEX_NONE;
	const TArray<FAshenItem>& Items = bFromBag ? Who.Bag : Who.Worn;
	const int32 Picked = bFromBag ? PickedBag : PickedWorn;
	if (!Items.IsValidIndex(Picked))
	{
		return SNew(SSpacer);
	}
	auto Done = [this]
	{
		PickedBag = PickedWorn = INDEX_NONE;
		bDiscarding = false;
		Rebuild();
	};
	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
	auto Put = [&Buttons](TSharedRef<SWidget> Button)
	{
		Buttons->AddSlot().AutoWidth().Padding(3.f, 0.f)[Button];
	};
	const FAshenItem Item = Items[Picked];
	const bool bCanMove = bFromBag ? Game->CannotEquip(Item).IsEmpty() : Item.Slot != TEXT("Weapon");
	if (bCanMove)
	{
		Put(Choice(bFromBag ? TEXT("Equip") : TEXT("Take off"), true, [this, bFromBag, Picked, Done]
		{
			const bool bChanged = bFromBag ? Game->Equip(Picked) : Game->Unequip(Picked);
			if (bChanged)
			{
				OnChanged.ExecuteIfBound();
			}
			Done();
		}));
	}
	if (bFromBag && Game->CanSecond(Picked))
	{
		Put(Choice(TEXT("Off hand"), false, [this, Picked, Done]
		{
			if (Game->EquipSecond(Picked))
			{
				Note(TEXT("In the off hand: three fifths of its damage, and all else it gives"));
				OnChanged.ExecuteIfBound();
			}
			Done();
		}));
	}
	Put(Choice(Item.Locked ? TEXT("Unlock") : TEXT("Lock"), false, [this, bFromBag, Picked]
	{
		Game->ToggleLock(Picked, !bFromBag);
		Rebuild();
	}));
	if (bFromBag && !Item.Locked)
	{
		if (Game->CanSalvage(Item, bInTown))
		{
			Put(Choice(TEXT("Salvage"), false, [this, Picked, Done]
			{
				Note(Game->Salvage({ Picked }, bInTown));
				Done();
			}));
		}
		Put(Choice(bDiscarding ? TEXT("Click again to discard") : TEXT("Discard"), false, [this, Picked, Done, Rarity = Item.Rarity]
		{
			// Rare and better pieces take a second click.
			if (!bDiscarding && Rarity >= 2)
			{
				bDiscarding = true;
				Rebuild();
				return;
			}
			Game->Discard(Picked);
			Done();
		}));
	}
	Put(Choice(TEXT("Close"), false, Done));

	return Plate(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ItemCard(Items[Picked], bFromBag)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)[Buttons],
		Hex(TEXT("100B08"), 0.98f), Gold, 10.f, FMargin(18.f), 2.f);
}

TSharedRef<SWidget> SAshenFolio::Choice(const FString& Label, bool bLit, TFunction<void()> Action)
{
	return Press(Plate(Words(Label, 11, bLit ? Plain : Gold, true), bLit ? Hex(TEXT("8A3A14")) : Well, Gold, 7.f, FMargin(12.f, 6.f)), Action);
}

TSharedRef<SWidget> SAshenFolio::GearGrid()
{
	const FAshenCharacter& Who = Game->Hero();
	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	// A bag filled before it shrank still shows everything.
	const int32 Places = FMath::Max(Game->BagSpace(), Who.Bag.Num());
	for (int32 Index = 0; Index < Places; ++Index)
	{
		const FAshenItem* Item = Who.Bag.IsValidIndex(Index) ? &Who.Bag[Index] : nullptr;
		const bool bTicked = bSelecting && Ticked.Contains(Index);
		TSharedRef<SWidget> Inside = SNew(SSpacer);
		if (Item)
		{
			const bool bUpgrade = Game->IsUpgrade(*Item);
			const bool bWorse = !bUpgrade && Item->UsableBy(Who.HeroClass) && Game->Displaced(*Item)
				&& UAshenGame::Score(*Item) < UAshenGame::Score(*Game->Displaced(*Item)) - 0.5f;
			const FString Mark = bTicked ? TEXT("✔") : Item->Locked ? TEXT("■") : bUpgrade ? TEXT("▲") : bWorse ? TEXT("▼") : TEXT("");
			Inside = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Item->SlotName().ToUpper(), 7, Item->UsableBy(Who.HeroClass) ? Dim : Bad, true)]
					+ SHorizontalBox::Slot().AutoWidth()[Words(Mark, 8, bTicked || Item->Locked ? Gold : bUpgrade ? Good : Bad, true)]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture(PictureOf(*Item), 46.f)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).WidthOverride(82.f).HeightOverride(13.f).Clipping(EWidgetClipping::ClipToBounds)
					[
						Words(Item->Name, 8, RarityColor(Item->Rarity))
					]
				];
		}
		TSharedRef<SWidget> Cell = SNew(SBox).WidthOverride(108.f).HeightOverride(92.f)
			[
				Plate(Inside, bTicked ? Hex(TEXT("4A2A10")) : Well, bTicked ? Gold : Item ? RarityColor(Item->Rarity) : Line, 9.f, FMargin(6.f, 4.f), bTicked ? 3.f : 1.5f)
			];
		if (Item)
		{
			TSharedRef<SToolTip> Tip = SNew(SToolTip).BorderImage(Box(Well, Gold, 8.f, 1.5f))[ItemCard(*Item, true)];
			Cell = Press(Cell, [this, Index]
			{
				if (bSelecting)
				{
					if (!Ticked.Remove(Index) && Game->Hero().Bag.IsValidIndex(Index) && Game->CanSalvage(Game->Hero().Bag[Index], bInTown))
					{
						Ticked.Add(Index);
					}
				}
				else
				{
					PickedBag = Index;
					PickedWorn = INDEX_NONE;
					bDiscarding = false;
				}
				Rebuild();
			}, Tip);
		}
		Grid->AddSlot(Index % 6, Index / 6)[Cell];
	}
	return Grid;
}

TSharedRef<SWidget> SAshenFolio::SalvageBar()
{
	const FAshenCharacter& Who = Game->Hero();
	const TCHAR* Rarities[] = { TEXT("Common"), TEXT("Magic"), TEXT("Rare"), TEXT("Legendary") };
	TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
	auto Put = [&Bar](TSharedRef<SWidget> Button)
	{
		Bar->AddSlot().AutoWidth().Padding(3.f, 0.f)[Button];
	};
	if (bSelecting)
	{
		for (int32 Rarity = 0; Rarity < 3; ++Rarity)
		{
			Put(Choice(Rarities[Rarity], false, [this, Rarity]
			{
				const TArray<FAshenItem>& Bag = Game->Hero().Bag;
				for (int32 Index = 0; Index < Bag.Num(); ++Index)
				{
					if (Bag[Index].Rarity == Rarity && Game->CanSalvage(Bag[Index], bInTown))
					{
						Ticked.Add(Index);
					}
				}
				Rebuild();
			}));
		}
		Put(Choice(FString::Printf(TEXT("Salvage selected (%d)"), Ticked.Num()), true, [this]
		{
			Note(Game->Salvage(Ticked.Array(), bInTown));
			Ticked.Reset();
			bSelecting = false;
			Rebuild();
		}));
		Put(Choice(TEXT("Cancel"), false, [this]
		{
			Ticked.Reset();
			bSelecting = false;
			Rebuild();
		}));
		return Bar;
	}
	TSharedRef<SVerticalBox> Tools = SNew(SVerticalBox);
	auto Tool = [this, &Tools](const FString& Sign, const FString& Says, bool bLit, const FLinearColor& Colour, TFunction<void()> Action)
	{
		TSharedRef<SToolTip> Tip = SNew(SToolTip).BorderImage(Box(Well, Gold, 8.f, 1.5f))[Words(Says, 11, Plain)];
		Tools->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			Press(SNew(SBox).WidthOverride(40.f).HeightOverride(38.f)
				[
					SNew(SBorder).BorderImage(Box(bLit ? Hex(TEXT("8A3A14")) : Well, bLit ? Gold : Line, 7.f, 1.5f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						Words(Sign, 14, Colour, true)
					]
				], Action, Tip)
		];
	};
	Tool(TEXT("⚔"), TEXT("Auto-equip the best you carry"), false, Plain, [this]
	{
		const int32 Count = Game->EquipBest();
		Note(Count ? FString::Printf(TEXT("Equipped %d better piece%s"), Count, Count > 1 ? TEXT("s") : TEXT("")) : FString(TEXT("No upgrades in your bag")));
		if (Count)
		{
			OnChanged.ExecuteIfBound();
		}
		Rebuild();
	});
	Tool(TEXT("⇅"), TEXT("Sort"), false, Plain, [this]
	{
		Game->SortBag();
		Rebuild();
	});
	Tool(TEXT("□"), TEXT("Select pieces to salvage"), false, Plain, [this]
	{
		bSelecting = true;
		Rebuild();
	});
	const int32 Count = Game->SalvageAllPicks(bInTown).Num();
	Tool(TEXT("⚒"), FString::Printf(TEXT("Salvage all the marked rarities (%d)"), Count), Count > 0, Plain, [this]
	{
		Note(Game->Salvage(Game->SalvageAllPicks(bInTown), bInTown));
		Rebuild();
	});
	// Which rarities "salvage all" takes.
	for (int32 Rarity = 0; Rarity < 4; ++Rarity)
	{
		const bool bOn = (Who.SalvageRules & (1 << Rarity)) != 0;
		Tool(Rarity == 3 ? FString(TEXT("L+")) : FString(Rarities[Rarity]).Left(1), FString::Printf(TEXT("Salvage all takes %s pieces: %s"), Rarities[Rarity], bOn ? TEXT("yes") : TEXT("no")),
			false, bOn ? RarityColor(Rarity) : Dim * 0.6f, [this, Rarity]
		{
			Game->ToggleSalvageRule(Rarity);
			Rebuild();
		});
	}
	return Plate(Tools, Page, Line, 8.f, FMargin(4.f));
}

TSharedRef<SWidget> SAshenFolio::StockList()
{
	const FAshenCharacter& Who = Game->Hero();
	TSharedRef<SWrapBox> Held = SNew(SWrapBox).PreferredSize(800.f);
	int32 Count = 0;
	for (const FAshenMaterial& Material : UAshenGame::Materials())
	{
		const int32 Amount = Who.Materials.FindRef(Material.Key);
		const FString Sort = Material.Sort();
		// The second tab holds what monsters and the wild leave; the third, the crafting stock.
		const bool bWild = Sort == TEXT("part") || Sort == TEXT("trophy") || Sort == TEXT("elem"), bOfHands = Sort == TEXT("metal") || Sort == TEXT("wood") || Sort.StartsWith(TEXT("herb"));
		if (Amount <= 0 || bOfHands || bWild != (BagTab == 1))
		{
			continue;
		}
		++Count;
		Held->AddSlot().Padding(3.f)
		[
			SNew(SBox).WidthOverride(222.f).ToolTipText(FText::FromString(Material.About))
			[
				Plate(
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[Picture(FString(TEXT("Stuff/")) + Material.Key, 34.f)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Material.Name, 11, Hex(Material.Colour), true)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(FString::Printf(TEXT("x%d"), Amount), 11, Plain, true)],
					Well, Line, 7.f, FMargin(10.f, 8.f))
			]
		];
	}
	if (!Count)
	{
		return Words(BagTab == 1 ? TEXT("Nothing yet. Monsters leave these behind.") : TEXT("Nothing yet. Salvage gear to fill this."), 11, Dim);
	}
	return Held;
}

TSharedRef<SWidget> SAshenFolio::SatchelPage()
{
	const FAshenCharacter& Who = Game->Hero();
	auto Belt = [this](const TCHAR* Key, const TCHAR* Name, const TCHAR* Icon, int32 Count)
	{
		return Plate(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Plate(Words(Key, 12, Gold, true), Page, Gold, 4.f, FMargin(7.f, 3.f))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f)[Picture(Icon, 30.f, Count > 0 ? 1.f : 0.3f)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Words(FString::Printf(TEXT("%s  x%d"), Name, Count), 11, Plain, true)
			],
			Well, Count > 0 ? Good : Line, 8.f, FMargin(10.f, 5.f));
	};
	auto Tab = [this](const FString& Text, int32 Which)
	{
		const bool bOpen = BagTab == Which;
		return Press(Plate(Words(Text, 12, bOpen ? Plain : Dim, true), bOpen ? Hex(TEXT("8A3A14")) : Well, bOpen ? Gold : Line, 7.f, FMargin(14.f, 7.f)),
			[this, Which]
			{
				BagTab = Which;
				bSelecting = false;
				Ticked.Reset();
				Rebuild();
			});
	};

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)[Belt(TEXT("Q"), TEXT("Health potion"), TEXT("PotionHP"), Game->PotionCount(TEXT("hp")))]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Belt(TEXT("E"), TEXT("Mana potion"), TEXT("PotionMP"), Game->PotionCount(TEXT("mp")))]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[Words(TEXT("Bag"), 18, Gold, true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(10.f, 0.f)[Words(FString::Printf(TEXT("%d/%d"), Who.Bag.Num(), Game->BagSpace()), 13, Dim, true)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SBox).HeightOverride(7.f)
			[
				SNew(SProgressBar)
				.Percent(FMath::Clamp(Who.Bag.Num() / float(Game->BagSpace()), 0.f, 1.f))
				.FillColorAndOpacity(Hex(TEXT("C86A28")))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)[Tab(FString::Printf(TEXT("1  Gear %d/%d"), Who.Bag.Num(), Game->BagSpace()), 0)]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)[Tab(TEXT("2  Materials"), 1)]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)[Tab(TEXT("3  Crafting"), 2)]
			+ SHorizontalBox::Slot().FillWidth(1.15f).Padding(0.f, 0.f, 6.f, 0.f)[Tab(TEXT("4  Professions"), 4)]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Tab(TEXT("5  Supplies"), 3)]
		];
	if (BagTab == 0)
	{
		if (bSelecting)
		{
			Body->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[SalvageBar()];
		}
		Body->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center)[GearGrid()]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				bSelecting ? StaticCastSharedRef<SWidget>(SNew(SSpacer)) : SalvageBar()
			]
		];
	}
	else if (BagTab == 1)
	{
		Body->AddSlot().AutoHeight()[StockList()];
	}
	else if (BagTab == 3)
	{
		Body->AddSlot().AutoHeight()[SuppliesList()];
	}
	else if (BagTab == 4)
	{
		Body->AddSlot().AutoHeight()[TradesList()];
	}
	else
	{
		Body->AddSlot().AutoHeight()[StockList()];
	}
	const FString Foot = Notice.IsEmpty() ? FString(TEXT("Hover to inspect, click to choose. ▲ better than worn, ▼ worse, ■ locked. Legendaries salvage in town only.")) : Notice;
	Body->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[Plate(Words(Foot, 10, Plain, false, 790.f), Well, Line, 7.f, FMargin(12.f, 8.f))];
	return Body;
}

TSharedRef<SWidget> SAshenFolio::TradesList()
{
	const FAshenCharacter& Who = Game->Hero();
	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	struct FGood { FString Icon, Name, About; FLinearColor Hue; int32 Have; };
	for (const FAshenTradeOfHands& Trade : UAshenGame::Trades())
	{
		const FString Name(Trade.Name);
		TArray<FGood> Goods;
		if (Name == TEXT("Fishing"))
		{
			static const TCHAR* Rarity[] = { TEXT("Common"), TEXT("Uncommon"), TEXT("Rare"), TEXT("A great catch") };
			for (const FAshenFish& Each : UAshenGame::FishKinds())
			{
				const int32 Best = Who.FishBest.FindRef(Each.Key);
				Goods.Add({ FString(TEXT("Stuff/fish_")) + Each.Key, Each.Name, FString::Printf(TEXT("%s. Sells for %d.%s"), Rarity[FMath::Clamp(Each.Rank, 0, 3)], Each.Value, Best > 0 ? *FString::Printf(TEXT(" Your best: %d cm."), Best) : TEXT(" Not caught yet.")),
					FMath::Lerp(FLinearColor(FColor((Each.Colour >> 16) & 255, (Each.Colour >> 8) & 255, Each.Colour & 255)), FLinearColor::White, 0.3f), Who.Larder.FindRef(Each.Key) });
			}
		}
		else if (Name == TEXT("Cooking"))
		{
			for (const FAshenPantry& Each : UAshenGame::PantryKinds())
			{
				Goods.Add({ FString(TEXT("Stuff/pan_")) + Each.Key, Each.Name, FString::Printf(TEXT("For the pot. The market asks %d for it."), Each.Price), Hex(TEXT("E8CFA0")), Who.Larder.FindRef(Each.Key) });
			}
		}
		else
		{
			for (const FAshenMaterial& Each : UAshenGame::Materials())
			{
				const FString Sort = Each.Sort();
				if (Name == TEXT("Mining") ? Sort == TEXT("metal") : Name == TEXT("Logging") ? Sort == TEXT("wood") : Name == TEXT("Herbalism") && Sort.StartsWith(TEXT("herb")))
				{
					Goods.Add({ FString(TEXT("Stuff/")) + Each.Key, Each.Name, Each.About, Hex(Each.Colour), Who.Materials.FindRef(Each.Key) });
				}
			}
		}
		if (Goods.IsEmpty())
		{
			continue;
		}
		const FLinearColor Hue(FColor((Trade.Colour >> 16) & 255, (Trade.Colour >> 8) & 255, Trade.Colour & 255));
		Body->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 4.f)
		[
			SNew(SHorizontalBox).ToolTipText(FText::FromString(Trade.Where))
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Name, 14, Hue * 0.6f + Plain * 0.4f, true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f)[Words(FString::Printf(TEXT("level %d"), Game->TradeLevel(FName(*Name))), 11, Dim, true)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SBox).HeightOverride(6.f)[SNew(SProgressBar).Percent(Game->TradeProgress(FName(*Name))).FillColorAndOpacity(Hue)]
			]
		];
		TSharedRef<SWrapBox> Held = SNew(SWrapBox).PreferredSize(800.f);
		for (const FGood& Each : Goods)
		{
			const float Bright = Each.Have > 0 ? 1.f : 0.35f;
			Held->AddSlot().Padding(3.f)
			[
				SNew(SBox).WidthOverride(191.f).ToolTipText(FText::FromString(Each.About))
				[
					Plate(
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)[Picture(Each.Icon, 30.f, Bright)]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Each.Name, 10, Each.Have > 0 ? Each.Hue : Dim * 0.7f, true)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Each.Have > 0 ? FString::Printf(TEXT("x%d"), Each.Have) : FString(), 10, Plain, true)],
						Well, Each.Have > 0 ? Line : Line * 0.6f, 7.f, FMargin(8.f, 5.f))
				]
			];
		}
		Body->AddSlot().AutoHeight()[Held];
	}
	return Body;
}

TSharedRef<SWidget> SAshenFolio::SuppliesList()
{
	TSharedRef<SWrapBox> Held = SNew(SWrapBox).PreferredSize(800.f);
	struct FSupply { const TCHAR* Key; const TCHAR* About; };
	const FSupply Supplies[] = { { TEXT("hp0"), TEXT("22% health") }, { TEXT("hp"), TEXT("40% health") }, { TEXT("hp2"), TEXT("60% health") }, { TEXT("hp3"), TEXT("85% health") }, { TEXT("mp0"), TEXT("30% mana") }, { TEXT("mp"), TEXT("60% mana") },
		{ TEXT("mp2"), TEXT("85% mana") }, { TEXT("mp3"), TEXT("all mana") }, { TEXT("sp"), TEXT("+20% speed, 20 s") }, { TEXT("ar"), TEXT("+18% armor, 20 s") }, { TEXT("fu"), TEXT("+20% damage, 20 s") }, { TEXT("rg"), TEXT("mends for 10 s") },
		{ TEXT("rs"), TEXT("home from any floor (T)") }, { TEXT("fe"), TEXT("burns up in your place") } };
	int32 Count = 0;
	for (const FSupply& Each : Supplies)
	{
		const FName Key(Each.Key);
		const int32 Have = Game->Hero().Potions.FindRef(Key);
		if (Have <= 0)
		{
			continue;
		}
		++Count;
		const FString Name = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Key).DisplayName;
		Held->AddSlot().Padding(3.f)
		[
			Press(SNew(SBox).WidthOverride(256.f)
				[
					Plate(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 9.f, 0.f)[Picture(TEXT("Stuff/Pot_") + Key.ToString(), 38.f)]
						+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%s   x%d"), *Name, Have), 12, Plain, true)]
						+ SVerticalBox::Slot().AutoHeight()[Words(FString(Each.About) + (Key == TEXT("fe") ? TEXT("") : TEXT("    click to use")), 9, Dim)]],
						Well, Line, 7.f, FMargin(10.f, 8.f))
				], [this, Key, Name]
				{
					// Taken when the book is closed and the world goes on.
					if (Game->UseSupply(Key))
					{
						Note(TEXT("Used: ") + Name);
						if (Key == TEXT("rs"))
						{
							OnClose.ExecuteIfBound();
							return;
						}
					}
					Rebuild();
				})
		];
	}
	return Count ? StaticCastSharedRef<SWidget>(Held) : Words(TEXT("No potions, tonics or scrolls. The Ashbloom Apothecary sells them."), 11, Dim);
}

TSharedRef<SWidget> SAshenFolio::ContractsPage()
{
	const FAshenCharacter& Who = Game->Hero();
	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	const UAshenGame::FRankName& Rank = UAshenGame::GuildRanks()[Game->GuildRank()];
	Body->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
	[
		Plate(Words(FString::Printf(TEXT("%s rank      %d standing      %d quests completed"), Rank.Name, Who.Standing, Who.QuestsDone), 14, Hex(Rank.Colour), true), Well, Hex(Rank.Colour), 8.f, FMargin(14.f, 10.f), 2.f)
	];
	if (Who.Quests.IsEmpty())
	{
		Body->AddSlot().AutoHeight()[Words(TEXT("No active quests. Take a notice from the Quest Board in the Adventurers' Guild."), 12, Dim, false, 780.f)];
	}
	for (int32 Index = 0; Index < Who.Quests.Num(); ++Index)
	{
		const FAshenQuest& Quest = Who.Quests[Index];
		const int32 Done = Game->QuestProgress(Quest);
		const bool bDone = Done >= Quest.Need;
		Body->AddSlot().AutoHeight().Padding(0.f, 4.f)
		[
			Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Quest.Title, 15, bDone ? Good : Gold, true)]
					+ SHorizontalBox::Slot().AutoWidth()[Words(bDone ? FString(TEXT("Return to the guild")) : FString::Printf(TEXT("%d / %d"), Done, Quest.Need), 12, bDone ? Good : Plain, true)]
				]
				+ SVerticalBox::Slot().AutoHeight()[Words(Quest.Story, 10, Dim, false, 760.f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[Words(Quest.Goal, 12, Plain, true)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(7.f)[SNew(SProgressBar).Percent(static_cast<float>(Done) / FMath::Max(Quest.Need, 1)).FillColorAndOpacity(bDone ? Good : Hex(TEXT("C86A28")))]],
				Well, bDone ? Good : Line, 9.f, FMargin(14.f, 10.f))
		];
	}
	return Body;
}

TSharedRef<SWidget> SAshenFolio::BestiaryPage()
{
	struct FLore { const TCHAR* Race; const TCHAR* Text; const TCHAR* Fights; };
	static const FLore Lore[] = {
		{ TEXT("goblin"), TEXT("Goblins came down into the ash long before the first delvers, and they never left. Alone a goblin is a coward; in a crowd it is brave enough to kill you."), TEXT("Swarms the weakest target. Flees from heavy hits, then circles back.") },
		{ TEXT("wolf"), TEXT("Ash wolves hunt the upper caverns in packs led by an alpha. They can track a wounded delver for miles."), TEXT("Fast and relentless. Kill the alpha and the rest falter.") },
		{ TEXT("bat"), TEXT("Cave bats roost in the high vaults by the thousand. Fragile, but maddening to hit."), TEXT("Erratic swoops in and out of reach. Area attacks work best.") },
		{ TEXT("spider"), TEXT("Spiders spin across the corridors and wait. Their venom thins blood and slows the heart."), TEXT("Spits venom from range. Keep moving.") },
		{ TEXT("slime"), TEXT("Slimes are what the dungeon does with its leftovers. They dissolve whatever they swallow."), TEXT("Tough and slow. Do not let it corner you.") },
		{ TEXT("skeleton"), TEXT("The dead of the old kingdoms still stand watch, with the drill and discipline they had in life."), TEXT("Fights in formation. Holy light shatters them.") },
		{ TEXT("cultist"), TEXT("The Ashen Cult worships the thing that burns at the bottom of the dungeon. Its high priests no longer remember being human."), TEXT("Shields and curses its allies. Kill the casters first.") },
		{ TEXT("orc"), TEXT("Orc war-bands push up from the deep halls every few winters. They respect strength and nothing else."), TEXT("Hits hard. Dodge the wind-up, punish the recovery.") },
		{ TEXT("golem"), TEXT("Golems were built to guard the old vaults, and still obey orders given a thousand years ago."), TEXT("Slow, armored and devastating up close. Stay out of the ring.") },
		{ TEXT("wraith"), TEXT("Wraiths are the echoes of delvers who died afraid. They feed on warmth."), TEXT("Spectral casters. Use the elements against them.") },
		{ TEXT("dragon"), TEXT("Dragons nest where the dungeon runs hottest and oldest. The young are dangerous; the grown ones are a catastrophe."), TEXT("Step out of the breath and close the distance between breaths.") },
		{ TEXT("bear"), TEXT("Cave bears sleep through whole reigns of kings, and wake badly."), TEXT("Charges, then mauls. Sidestep the charge.") },
		{ TEXT("crab"), TEXT("Something in the flooded halls made them grow. The shell turns a blade."), TEXT("Heavy shell, slow turns. Get behind it.") },
		{ TEXT("imp"), TEXT("Sparks that learned to laugh. Where there is one, something hotter sent it."), TEXT("Quick and fragile, throws fire from afar.") },
		{ TEXT("gobtaur"), TEXT("A goblin rider fused to a war-horse. Nobody admits to having done it."), TEXT("Rides you down. Keep a pillar between you.") },
		{ TEXT("minotaur"), TEXT("The maze has no way out; it ate it."), TEXT("Winds up slowly and hits like a falling wall.") },
		{ TEXT("croc"), TEXT("The Mire was a valley before the water came. The crocodiles came with it and found the hunting good. Delvers learn to count the logs in black water, and to count them again."), TEXT("Lies still, then lunges in a straight line. If it catches you it rolls: two more bites. Step aside and strike its flank while it turns.") } };
	const FAshenCharacter& Who = Game->Hero();
	TSharedRef<SVerticalBox> Names = SNew(SVerticalBox);
	const FLore* Open = nullptr;
	for (const FLore& Each : Lore)
	{
		const FName Race(Each.Race);
		const int32 Slain = Who.Slain.FindRef(Race);
		if (Slain > 0 && PickedRace.IsNone())
		{
			PickedRace = Race;
		}
		Open = PickedRace == Race && Slain > 0 ? &Each : Open;
		const FString Name = Slain > 0 ? AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Race).DisplayName : FString(TEXT("? ? ?"));
		Names->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			Press(Plate(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Name, 12, Slain > 0 ? Plain : Dim, true)]
				+ SHorizontalBox::Slot().AutoWidth()[Words(FString::Printf(TEXT("%d%%"), FMath::Min(100, Slain * 100 / UAshenGame::MasteredAt(Race))), 10, Slain >= UAshenGame::MasteredAt(Race) ? Good : Gold, true)],
				PickedRace == Race ? Hex(TEXT("4A2E12")) : Well, PickedRace == Race ? Gold : Line, 7.f, FMargin(10.f, 5.f)), [this, Race] { PickedRace = Race; Rebuild(); })
		];
	}
	TSharedRef<SVerticalBox> Entry = SNew(SVerticalBox);
	if (Open)
	{
		const FName Race(Open->Race);
		const FAshenRaceRow Row = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Race);
		const int32 Slain = Who.Slain.FindRef(Race);
		Entry->AddSlot().AutoHeight()[Words(Row.DisplayName, 22, Hex(*Row.Colour), true)];
		Entry->AddSlot().AutoHeight().Padding(0.f, 2.f)[Words(FString::Printf(TEXT("%d slain"), Slain), 12, Gold, true)];
		Entry->AddSlot().AutoHeight().Padding(0.f, 8.f)[Words(Open->Text, 12, Plain, false, 480.f)];
		// More is known the more of them have fallen.
		Entry->AddSlot().AutoHeight()[Words(Slain >= 10 ? FString(TEXT("In a fight:  ")) + Open->Fights : FString(TEXT("Slay 10 to learn how it fights.")), 12, Slain >= 10 ? Good : Dim, false, 480.f)];
		Entry->AddSlot().AutoHeight().Padding(0.f, 8.f)[Words(Slain >= 25 ? FString::Printf(TEXT("Health x%.2f     Damage x%.2f     Speed x%.2f"), Row.HealthMod, Row.DamageMod, Row.SpeedMod) : FString(TEXT("Slay 25 to know its measure.")), 11, Slain >= 25 ? Plain : Dim, true)];
		for (const TPair<FName, FString>& Role : Row.RoleNames)
		{
			const FName Key(*(Race.ToString() + TEXT(":") + Role.Key.ToString()));
			const int32 Count = Who.Slain.FindRef(Key);
			Entry->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(200.f)[Words(Count ? Row.DisplayName + TEXT(" ") + Role.Value : FString(TEXT("? ? ?")), 11, Count ? Plain : Dim)]]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[SNew(SBox).HeightOverride(7.f)[SNew(SProgressBar).Percent(FMath::Min(1.f, static_cast<float>(Count) / UAshenGame::MasteredAt(Key))).FillColorAndOpacity(Hex(TEXT("D8A040")))]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)[Words(FString::Printf(TEXT("%d/%d"), Count, UAshenGame::MasteredAt(Key)), 10, Dim)]
			];
		}
		if (const TArray<const FAshenKin*> Kinds = FAshenKin::OfRace(Race); Kinds.Num())
		{
			Entry->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 2.f)[Words(TEXT("Of the elements"), 12, Gold, true)];
			for (const FAshenKin* Kin : Kinds)
			{
				const int32 Count = Who.Slain.FindRef(Kin->Page());
				const FString Leaves(Kin->Effect);
				const FString Does = Leaves == TEXT("burn") ? TEXT("sets you alight") : Leaves == TEXT("chill") ? TEXT("chills and slows") : Leaves == TEXT("shock") ? TEXT("shocks") : Leaves == TEXT("poison") ? TEXT("poisons") : TEXT("drains your life");
				Entry->AddSlot().AutoHeight().Padding(0.f, 2.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(200.f)[Words(Count ? FString(Kin->Names[0]) : FString(TEXT("? ? ?")), 11, Count ? FMath::Lerp(Kin->Glow(), Plain, 0.35f) : Dim, Count > 0)]]
					+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Count ? AshenStyle::Said(Kin->Element) + TEXT(", ") + Does : FString(), 10, Dim)]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)[Words(Count ? FString::FromInt(Count) : FString(), 10, Dim)]
				];
			}
		}
		Entry->AddSlot().AutoHeight().Padding(0.f, 10.f)[Words(TEXT("Full pages earn a bounty at the Adventurers' Guild."), 10, Dim)];
	}
	else
	{
		Entry->AddSlot().AutoHeight()[Words(TEXT("Nothing is written until you have met it."), 12, Dim)];
	}
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(250.f)[Names]]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(14.f, 0.f, 0.f, 0.f)[Plate(Entry, Well, Line, 9.f, FMargin(18.f, 14.f))];
}

TSharedRef<SWidget> SAshenFolio::SkillCard()
{
	const FAshenTreeRow* Skill = Game->SkillTree().Find(PickedSkill);
	if (!Skill)
	{
		return Words(TEXT("Choose a skill to read it, learn it or put it on the bar."), 11, Dim, false, CardWide);
	}
	const int32 Rank = Game->Rank(PickedSkill);
	TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
	auto Add = [this, &Card](const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false)
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 2.f)[Words(Text, Size, Color, bBold, CardWide)];
	};
	Card->AddSlot().AutoHeight().HAlign(HAlign_Center)[Picture(TEXT("Skills/") + PickedSkill.ToString(), 64.f)];
	Add(Skill->DisplayName, 15, ElementColor(Skill->Element), true);
	Add(FString::Printf(TEXT("%s  -  rank %d / %d"), *Skill->Element, Rank, UAshenGame::MaxRank), 10, Dim);
	Add(Skill->Description, 10, Plain);
	Add(FString::Printf(TEXT("%.0f mana    %.1f s cooldown"), Skill->Mana, Skill->Cooldown), 10, Dim);
	if (Skill->Power > 0.f)
	{
		Add(FString::Printf(TEXT("%.0f%% weapon damage"), Skill->Power * 100.f * (1.f + 0.05f * FMath::Max(Rank - 1, 0))), 11, Plain, true);
	}
	const FString Why = Game->CannotLearn(PickedSkill);
	if (!Why.IsEmpty())
	{
		Add(Why, 10, Bad);
	}
	else
	{
		Card->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			Choice(Rank ? TEXT("Raise rank (1 point)") : TEXT("Learn (1 point)"), true, [this]
			{
				Game->Learn(PickedSkill);
				OnChanged.ExecuteIfBound();
				Rebuild();
			})
		];
	}
	if (Rank > 0)
	{
		const int32 Place = Game->Hero().Bar.IndexOfByKey(PickedSkill);
		Add(Place != INDEX_NONE ? FString::Printf(TEXT("On key %d. Put it on another:"), (Place + 1) % 10) : FString(TEXT("Put it on key:")), 11, Gold, true);
		TSharedRef<SWrapBox> Keys = SNew(SWrapBox).PreferredSize(CardWide).InnerSlotPadding(FVector2D(4.0, 4.0));
		for (int32 Index = 0; Index < UAshenGame::BarSize; ++Index)
		{
			const bool bHere = Index == Place;
			const bool bTaken = Game->Hero().Bar.IsValidIndex(Index) && !Game->Hero().Bar[Index].IsNone();
			Keys->AddSlot()
			[
				Press(SNew(SBox).WidthOverride(46.f).HeightOverride(30.f)
					[
						Plate(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(FString::FromInt((Index + 1) % 10), 12, bHere ? Plain : bTaken ? Dim : Gold, true)],
							bHere ? Hex(TEXT("8A3A14")) : Well, bHere ? Gold : Line, 6.f, FMargin(2.f))
					], [this, Index, bHere]
				{
					bHere ? Game->ClearBar(Index) : (void)Game->PutOnBar(PickedSkill, Index);
					OnChanged.ExecuteIfBound();
					Rebuild();
				})
			];
		}
		Card->AddSlot().AutoHeight().Padding(0.f, 4.f)[Keys];
	}
	return Card;
}

const FSlateBrush* SAshenFolio::Icon(const FString& Asset)
{
	Picture(Asset, 32.f);
	const TSharedPtr<FSlateBrush>* Found = Brushes.Find(Asset);
	return Found ? Found->Get() : FCoreStyle::Get().GetBrush("NoBrush");
}

TSharedRef<SWidget> SAshenFolio::KeysRow()
{
	const FAshenCharacter& Who = Game->Hero();
	auto Put = [this](FName Skill, int32 Index)
	{
		if (Game->PutOnBar(Skill, Index))
		{
			AshenVoice::Play(Game.Get(), TEXT("page"), 0.6f);
		}
		PickingKey = INDEX_NONE;
		OnChanged.ExecuteIfBound();
		Rebuild();
	};
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("Skill bar"), 13, Gold, true)]
			+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("Click a key to choose,\nor drag skills here.\nRight-click empties it."), 9, Dim)]
		];
	for (int32 Index = 0; Index < UAshenGame::BarSize; ++Index)
	{
		const FName Id = Who.Bar.IsValidIndex(Index) ? Who.Bar[Index] : FName();
		const FAshenTreeRow* Skill = Id.IsNone() ? nullptr : Game->SkillTree().Find(Id);
		const FString Asset = TEXT("Skills/") + Id.ToString();
		const bool bPicking = PickingKey == Index;
		TSharedRef<SOverlay> Face = SNew(SOverlay);
		if (Skill)
		{
			Face->AddSlot()[Picture(Asset, 44.f)];
		}
		Face->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top)[Words(FString::FromInt((Index + 1) % 10), 9, Skill ? Plain : Dim, true)];
		TSharedRef<SWidget> Made = SNew(SAshenGrip)
			.Skill(Skill ? Id : FName())
			.Seen(Skill ? Icon(Asset) : nullptr)
			.OnPress([this, Index, bPicking] { PickingKey = bPicking ? INDEX_NONE : Index; Rebuild(); })
			.OnRightPress([this, Index] { Game->ClearBar(Index); OnChanged.ExecuteIfBound(); Rebuild(); })
			.OnPut([Put, Index](FName Carried) { Put(Carried, Index); })
			[
				SNew(SBox).WidthOverride(52.f).HeightOverride(52.f)
				[
					Plate(Face, bPicking ? Hex(TEXT("4A2E12")) : Well, bPicking ? Gold : Skill ? ElementColor(Skill->Element) : Line, 8.f, FMargin(4.f), bPicking ? 3.f : 1.5f)
				]
			];
		if (Skill)
		{
			Made->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Gold, 8.f, 1.5f))[Words(Skill->DisplayName + TEXT("\n") + Skill->Description, 11, Plain, false, 300.f)]);
		}
		Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)[Made];
	}
	TSharedRef<SVerticalBox> All = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Row];
	if (PickingKey != INDEX_NONE)
	{
		TSharedRef<SWrapBox> Known = SNew(SWrapBox).PreferredSize(790.f).InnerSlotPadding(FVector2D(5.0, 5.0));
		for (const TPair<FName, FAshenTreeRow>& Each : Game->SkillTree())
		{
			if (Each.Value.Path != Who.Path || Game->Rank(Each.Key) <= 0)
			{
				continue;
			}
			const FName Id = Each.Key;
			const int32 Place = Who.Bar.IndexOfByKey(Id), Key = PickingKey;
			Known->AddSlot()
			[
				Press(SNew(SBox).WidthOverride(190.f)
				[
					Plate(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 7.f, 0.f)[Picture(TEXT("Skills/") + Id.ToString(), 30.f)]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Each.Value.DisplayName, 10, Plain, true, 105.f)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Place != INDEX_NONE ? FString::FromInt((Place + 1) % 10) : FString(), 10, Gold, true)],
						Place == Key ? Hex(TEXT("4A2E12")) : Well, ElementColor(Each.Value.Element), 7.f, FMargin(6.f, 4.f))
				], [Put, Id, Key] { Put(Id, Key); })
			];
		}
		All->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Words(FString::Printf(TEXT("What goes on key %d?"), (PickingKey + 1) % 10), 13, Gold, true)]
				+ SVerticalBox::Slot().AutoHeight()[Known], Hex(TEXT("1A110B")), Gold, 9.f, FMargin(10.f))
		];
	}
	return All;
}

TSharedRef<SWidget> SAshenFolio::SkillsPage()
{
	const FAshenCharacter& Who = Game->Hero();
	TArray<FName> PathNames;
	TArray<FAshenPathRow> Paths;
	AshenData::Rows(TEXT("DT_Paths"), PathNames, Paths);

	TSharedRef<SWrapBox> Ways = SNew(SWrapBox).PreferredSize(800.f);
	for (int32 Index = 0; Index < PathNames.Num(); ++Index)
	{
		if (Paths[Index].HeroClass != Who.HeroClass)
		{
			continue;
		}
		const bool bOpen = PathNames[Index] == Who.Path;
		const FName Name = PathNames[Index];
		Ways->AddSlot().Padding(0.f, 0.f, 6.f, 6.f)
		[
			Press(Plate(Words(Paths[Index].DisplayName, 11, bOpen ? Gold : Plain, true), bOpen ? Hex(TEXT("000000"), 0.5f) : Well, bOpen ? Gold : Line, 7.f, FMargin(11.f, 6.f)),
				[this, Name]
				{
					Game->SetPath(Name);
					PickedSkill = NAME_None;
					OnChanged.ExecuteIfBound();
					Rebuild();
				})
		];
	}
	const FAshenPathRow Way = Game->Path();

	static const TCHAR* const TabKeys[] = { TEXT("m"), TEXT("d"), TEXT("s") };
	const FString TabNames[] = {
		(Way.Elements.IsValidIndex(0) ? Way.Elements[0] : FString(TEXT("Main"))) + TEXT(" arts"),
		[&Way]
		{
			auto Full = [](const FString& Short) { return Short == TEXT("str") ? TEXT("Strength") : Short == TEXT("dex") ? TEXT("Dexterity") : Short == TEXT("vit") ? TEXT("Vitality") : Short == TEXT("ene") ? TEXT("Energy") : TEXT("Luck"); };
			return Way.Recommended.Num() > 1 ? FString::Printf(TEXT("%s & %s"), Full(Way.Recommended[0]), Full(Way.Recommended[1])) : FString(TEXT("Craft"));
		}(),
		(Way.Elements.IsValidIndex(1) ? Way.Elements[1] : FString(TEXT("Second"))) + TEXT(" mastery") };
	const FLinearColor TabHues[] = { Way.Elements.IsValidIndex(0) ? ElementColor(Way.Elements[0]) : Gold, Gold, Way.Elements.IsValidIndex(1) ? ElementColor(Way.Elements[1]) : Gold };

	// Every skill of the path at once: three boughs of two branches, each skill hanging from the one below it.
	struct FSpot { FName Id; const FAshenTreeRow* Skill; int32 Column; };
	TArray<FSpot> Spots;
	int32 Tiers[3] = { 1, 1, 1 }, Have[3] = {}, Of[3] = {};
	for (const TPair<FName, FAshenTreeRow>& Each : Game->SkillTree())
	{
		if (Each.Value.Path != Who.Path)
		{
			continue;
		}
		for (int32 Bough = 0; Bough < 3; ++Bough)
		{
			if (Each.Value.Tab == TabKeys[Bough])
			{
				Spots.Add({ Each.Key, &Each.Value, Bough * 2 + FMath::Clamp(Each.Value.Column, 0, 1) });
				Tiers[Bough] = FMath::Max(Tiers[Bough], Each.Value.Tier + 1);
				++Of[Bough];
				Have[Bough] += Game->Rank(Each.Key) > 0 ? 1 : 0;
			}
		}
	}
	if (PickedSkill.IsNone())
	{
		for (const FSpot& Each : Spots)
		{
			if (Each.Column == 0 && Each.Skill->Tier == 0)
			{
				PickedSkill = Each.Id;
			}
		}
	}
	TArray<SAshenTree::FNode> Nodes;
	TSharedRef<SCanvas> Hung = SNew(SCanvas);
	for (const FSpot& Each : Spots)
	{
		const int32 Bough = Each.Column / 2, Rank = Game->Rank(Each.Id), Tier = Each.Skill->Tier;
		const bool bCan = Game->CannotLearn(Each.Id).IsEmpty();
		SAshenTree::FNode& Node = Nodes.AddDefaulted_GetRef();
		Node.At = SAshenTree::Place(Each.Column, Tier, Tiers[Bough]);
		Node.From = Tier > 0 ? SAshenTree::Place(Each.Column, Tier - 1, Tiers[Bough]) : SAshenTree::Root() - FVector2f(0.f, 14.f);
		Node.Hue = ElementColor(Each.Skill->Element);
		Node.Share = float(Rank) / UAshenGame::MaxRank;
		Node.bLearnt = Rank > 0;
		Node.bCan = bCan;
		Node.bPicked = Each.Id == PickedSkill;
		Node.bRoot = Tier == 0;
		const FName Id = Each.Id;
		const FString State = Rank ? FString::Printf(TEXT("%d/%d"), Rank, UAshenGame::MaxRank) : bCan ? FString(TEXT("Learn")) : Who.Level < UAshenGame::LevelFor(Each.Skill->Tab, Tier) ? FString::Printf(TEXT("Lv %d"), UAshenGame::LevelFor(Each.Skill->Tab, Tier)) : FString();
		const FVector2D Middle(Node.At);
		Hung->AddSlot().Position(Middle).Size(FVector2D(92.0, 92.0)).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SAshenGrip)
				.Skill(Rank ? Id : FName())
				.Seen(Icon(TEXT("Skills/") + Id.ToString()))
				.OnPress([this, Id] { PickedSkill = Id; Rebuild(); })
				[
					Picture(TEXT("Skills/") + Id.ToString(), 46.f, Rank || bCan ? 1.f : 0.32f)
				]
			]
		];
		Hung->AddSlot().Position(Middle + FVector2D(0.0, 27.0)).Size(FVector2D(92.0, 18.0)).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).HAlign(HAlign_Center).Visibility(State.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			[
				Plate(Words(State, 8, bCan ? Good : Rank ? Plain : Dim, true), Page, Rank ? Gold : bCan ? Good : Line, 6.f, FMargin(6.f, 0.f), 1.f)
			]
		];
		Hung->AddSlot().Position(Middle + FVector2D(0.0, 43.0)).Size(FVector2D(91.0, 16.0)).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).HAlign(HAlign_Center).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)[Plate(Words(Each.Skill->DisplayName, 9, Rank ? Plain : Dim, true), Hex(TEXT("0A0604"), 0.72f), Clear, 5.f, FMargin(4.f, 0.f), 0.f)]
			]
		];
	}
	for (int32 Bough = 0; Bough < 3; ++Bough)
	{
		Hung->AddSlot().Position(FVector2D(90.8 + 179.2 * Bough, 0.0)).Size(FVector2D(176.0, 34.0)).HAlign(HAlign_Center).VAlign(VAlign_Top)
		[
			SNew(SBox).HAlign(HAlign_Center).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(TabNames[Bough], 12, TabHues[Bough], true)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(FString::Printf(TEXT("%d of %d learnt"), Have[Bough], Of[Bough]), 8, Dim)]
			]
		];
	}
	Hung->AddSlot().Position(FVector2D(SAshenTree::Root())).Size(FVector2D(52.0, 52.0)).HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture(TEXT("Emblems/") + Who.HeroClass.ToString(), 52.f)];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Ways]
				+ SVerticalBox::Slot().AutoHeight()[Words(Way.Description, 10, Dim, false, 520.f)]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
			[
				Words(FString::Printf(TEXT("%d skill point%s"), Who.SkillPoints, Who.SkillPoints == 1 ? TEXT("") : TEXT("s")), 12, Who.SkillPoints ? Good : Gold, true)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Choice(TEXT("Respec"), false, [this]
				{
					Game->Respec();
					PickedSkill = NAME_None;
					OnChanged.ExecuteIfBound();
					Rebuild();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Plate(SNew(SBox).WidthOverride(SAshenTree::Wide).HeightOverride(SAshenTree::High)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[SNew(SAshenTree).Nodes(Nodes)]
						+ SOverlay::Slot()[Hung]
					], Hex(TEXT("130C08")), Hex(TEXT("6E4A1E")), 10.f, FMargin(4.f))
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				Plate(SNew(SBox).HeightOverride(SAshenTree::High - 12.f)[SNew(SScrollBox) + SScrollBox::Slot()[SkillCard()]], Well, Line, 9.f, FMargin(10.f))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Plate(KeysRow(), Well, Line, 9.f, FMargin(10.f, 6.f))];
}
