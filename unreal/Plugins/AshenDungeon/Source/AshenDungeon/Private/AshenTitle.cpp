#include "AshenTitle.h"

#include "AshenData.h"
#include "AshenStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FLinearColor Ink(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Colour(FColor::FromHex(Code));
		Colour.A = Alpha;
		return Colour;
	}

	const FLinearColor Gold = Ink(TEXT("F3DFA6")), Amber = Ink(TEXT("E0BE74")), Faint = Ink(TEXT("8F8069")), Pale = Ink(TEXT("E9DEC8"));

	/** The callings, in A.D's own words. */
	const TMap<FString, FString>& Words()
	{
		static const TMap<FString, FString> Said = {
		{ TEXT("Berserker"), TEXT("Burns hot and swings hard. The closer to death, the harder the axe falls.") },
		{ TEXT("Guardian"), TEXT("A wall of earth and iron that dares everything to swing at it.") },
		{ TEXT("Skald"), TEXT("Sings the war-line forward and mends it between verses.") },
		{ TEXT("Ironclad"), TEXT("Frozen plate, patient blade. Slows whatever reaches it.") },
		{ TEXT("Red Mage"), TEXT("Looses fire like a pack of hounds and lets it hunt.") },
		{ TEXT("Green Mage"), TEXT("Waters what is living and lets the marsh have the rest.") },
		{ TEXT("Black Mage"), TEXT("Drowns foes in dark water from a safe distance. Fragile up close.") },
		{ TEXT("White Mage"), TEXT("Steady light, cool frost. The healer others are measured by.") },
		{ TEXT("Tidebinder"), TEXT("Drags enemies under and drinks back what they lose.") },
		{ TEXT("Spellblade"), TEXT("Steps in close and strikes with lightning in the steel.") },
		{ TEXT("Assassin"), TEXT("Marks one target, vanishes, and finishes it from behind.") },
		{ TEXT("Trickster"), TEXT("Never where the blow lands. Cuts, feints and is gone.") },
		{ TEXT("Duskwarden"), TEXT("Holds the enemy's eye while standing half in shadow.") },
		{ TEXT("Hexweaver"), TEXT("Unpicks the enemy with hexes and stitches allies back together.") },
		{ TEXT("Crusader"), TEXT("Holy fire on a shield. Draws the fight in and burns it.") },
		{ TEXT("Warden"), TEXT("Consecrates the ground it stands on and will not leave it.") },
		{ TEXT("Inquisitor"), TEXT("Passes judgement at range with light and arcane law.") },
		{ TEXT("Hearthkeeper"), TEXT("Keeps a stone hearth burning that heals whoever stands near.") },
		{ TEXT("Hunter"), TEXT("Knows the ground, the wind and where the arrow will be needed.") },
		{ TEXT("Stormcaller"), TEXT("Every arrow brings wind and rain with it.") },
		{ TEXT("Beastwarden"), TEXT("Fights shoulder to shoulder with a beast and takes the hits for it.") },
		{ TEXT("Windwalker"), TEXT("Light feet, quick arrows and a breeze that lifts the wounded.") },
		{ TEXT("Lich"), TEXT("Raises the dead, freezes the living.") },
		{ TEXT("Plaguebearer"), TEXT("Wades in with a scythe and lets the rot do the holding.") },
		{ TEXT("Rimeseer"), TEXT("Wards allies in frost and lets cold water close their wounds.") },
		{ TEXT("Soulbinder"), TEXT("Ties souls together so no one falls alone.") },
		{ TEXT("Spiritcaller"), TEXT("Calls river spirits to heal, shield and wash away harm.") },
		{ TEXT("Warchanter"), TEXT("Drums the party faster and louder until the enemy breaks.") },
		{ TEXT("Earthshaker"), TEXT("Splits the floor open, then calls the storm into the crack.") },
		{ TEXT("Stormwall"), TEXT("Stands in the lightning and passes it on to whoever strikes.") },
		{ TEXT("Stonemender"), TEXT("Sets broken things like stone: slowly, and for good.") } };
		return Said;
	}

	const FSlateBrush* Picture(const TCHAR* Name, float Size)
	{
		static TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
		static TArray<TStrongObjectPtr<UTexture2D>> Kept;
		TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(Name);
		if (!Brush.IsValid())
		{
			Brush = MakeShared<FSlateBrush>();
			Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
			Brush->ImageSize = FVector2D(Size, Size);
			if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/Title/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Kept.Emplace(Texture);
				Brush->SetResourceObject(Texture);
				Brush->DrawAs = ESlateBrushDrawType::Image;
			}
		}
		return Brush.Get();
	}

	/** The frames of A.D's menus: dark wood edged in brass, lit when chosen. */
	const FSlateBrush* Plate(int32 Kind)
	{
		static const FSlateRoundedBoxBrush Still(Ink(TEXT("1B110C"), 0.94f), 4.f, Ink(TEXT("4A3320")), 1.f);
		static const FSlateRoundedBoxBrush Over(Ink(TEXT("2E1C11"), 0.96f), 4.f, Ink(TEXT("9A7238")), 1.f);
		static const FSlateRoundedBoxBrush Lit(Ink(TEXT("5A3818")), 4.f, Ink(TEXT("F0C878")), 1.4f);
		static const FSlateRoundedBoxBrush Bright(Ink(TEXT("B07A2A")), 4.f, Ink(TEXT("F6D890")), 1.4f);
		static const FSlateRoundedBoxBrush Brighter(Ink(TEXT("D09A3E")), 4.f, Ink(TEXT("FFF0C0")), 1.6f);
		static const FSlateRoundedBoxBrush Sheet(Ink(TEXT("120A07"), 0.90f), 6.f, Ink(TEXT("6A4A28")), 1.2f);
		static const FSlateRoundedBoxBrush Alcove(Ink(TEXT("1A0F0A"), 0.95f), 46.f, Ink(TEXT("8A6232")), 1.6f);
		const FSlateBrush* All[] = { &Still, &Over, &Lit, &Bright, &Brighter, &Sheet, &Alcove };
		return All[FMath::Clamp(Kind, 0, 6)];
	}

	TSharedRef<STextBlock> Say(const FString& Text, int32 Size, const FLinearColor& Colour, bool bBook = true)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(Text, bBook, Size)).ColorAndOpacity(Colour);
	}

	/** Kind: 0 a choice, 1 a chosen one, 2 the way on. */
	TSharedRef<SWidget> Press(TSharedRef<SWidget> Inside, int32 Kind, TFunction<void()> Action, const FMargin& Pad = FMargin(14.f, 8.f))
	{
		TSharedRef<SButton> Button = SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0.f))
			.Cursor(EMouseCursor::Hand).HAlign(HAlign_Fill).VAlign(VAlign_Fill).OnClicked_Lambda([Action] { Action(); return FReply::Handled(); });
		const TWeakPtr<SButton> Weak = Button;
		Button->SetContent(SNew(SBorder).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(Pad).BorderImage_Lambda([Weak, Kind]()
		{
			const TSharedPtr<SButton> Pinned = Weak.Pin();
			const bool bOver = Pinned.IsValid() && Pinned->IsHovered();
			return Kind == 2 ? Plate(bOver ? 4 : 3) : Kind == 1 ? Plate(2) : Plate(bOver ? 1 : 0);
		})[Inside]);
		return Button;
	}

	TSharedRef<SWidget> Press(const FString& Label, int32 Kind, TFunction<void()> Action)
	{
		return Press(Say(Label, 12, Kind == 2 ? Ink(TEXT("1A0F08")) : Kind == 1 ? Gold : Pale), Kind, Action);
	}

	FLinearColor ElementColour(const FString& Element)
	{
		static const TMap<FString, FLinearColor> Colours = { { TEXT("Holy"), Ink(TEXT("FFE9A0")) }, { TEXT("Arcane"), Ink(TEXT("6AB0FF")) }, { TEXT("Nature"), Ink(TEXT("7ADF6A")) },
			{ TEXT("Death"), Ink(TEXT("B06AE0")) }, { TEXT("Fire"), Ink(TEXT("FF6A2A")) }, { TEXT("Ice"), Ink(TEXT("8FE3FF")) }, { TEXT("Water"), Ink(TEXT("2F9BFF")) },
			{ TEXT("Lightning"), Ink(TEXT("FFEE55")) }, { TEXT("Earth"), Ink(TEXT("B08A54")) }, { TEXT("Wind"), Ink(TEXT("BFEEE0")) }, { TEXT("Blade"), Ink(TEXT("E4E8EE")) },
			{ TEXT("Shadow"), Ink(TEXT("9ADF9A")) }, { TEXT("Primal"), Ink(TEXT("FFB347")) } };
		const FLinearColor* Found = Colours.Find(Element);
		return Found ? *Found : Pale;
	}

	const TCHAR* SkinTones[] = { TEXT("f6dcc6"), TEXT("f0cfae"), TEXT("e8c09a"), TEXT("dcae84"), TEXT("c99468"), TEXT("b07a50"), TEXT("94623e"), TEXT("7a4c30"),
		TEXT("5e3824"), TEXT("46291b"), TEXT("d8c4c8"), TEXT("a8b4a0") };
	const TCHAR* HairTones[] = { TEXT("15110f"), TEXT("2b1c14"), TEXT("4a2f1e"), TEXT("6e4527"), TEXT("94602f"), TEXT("b98a48"), TEXT("d9b56c"), TEXT("efe0b0"),
		TEXT("8a3418"), TEXT("b8501e"), TEXT("8c8a86"), TEXT("dcd9d2"), TEXT("3a4a78"), TEXT("6a2a5a"), TEXT("2f5a4a") };

	const FSlateBrush* Swatch(const TCHAR* Code, bool bChosen)
	{
		static TMap<FString, TSharedPtr<FSlateBrush>> Made;
		TSharedPtr<FSlateBrush>& Brush = Made.FindOrAdd(FString(Code) + (bChosen ? TEXT("+") : TEXT("-")));
		if (!Brush.IsValid())
		{
			Brush = MakeShared<FSlateRoundedBoxBrush>(Ink(Code), 16.f, bChosen ? Ink(TEXT("FFE6A0")) : Ink(TEXT("3A2A1C")), bChosen ? 3.f : 1.5f);
		}
		return Brush.Get();
	}
}

void SAshenTitle::Construct(const FArguments& Args)
{
	Game = Args._Game;
	OnFigure = Args._OnFigure;
	OnTurn = Args._OnTurn;
	OnNear = Args._OnNear;
	OnBegin = Args._OnBegin;
	OnLeave = Args._OnLeave;
	SetCanTick(false);
	// The embers and the turning gate need drawing afresh.
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateLambda([this](double, float)
	{
		Invalidate(EInvalidateWidgetReason::Paint);
		return EActiveTimerReturnType::Continue;
	}));
	Go(Args._Door);
}

void SAshenTitle::Tell()
{
	OnFigure.ExecuteIfBound(Door, Person, Calling);
}

void SAshenTitle::Go(EAshenDoor To)
{
	const bool bNew = Door != To;
	Door = To;
	if (bNew && (Door == EAshenDoor::Person || Door == EAshenDoor::Calling))
	{
		bNear = false;
		OnNear.ExecuteIfBound(0.f);
	}
	ChildSlot
	[
		Door == EAshenDoor::Title ? BuildTitle() : Door == EAshenDoor::Vault ? BuildVault() : Door == EAshenDoor::Person ? BuildPerson() : BuildCalling()
	];
	Tell();
}

int32 SAshenTitle::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out, int32 Layer,
	const FWidgetStyle& Style, bool bEnabled) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const bool bFull = Door == EAshenDoor::Title || Door == EAshenDoor::Vault;
	if (bFull)
	{
		// Ember-lit dark, warmest behind the middle.
		TArray<FSlateGradientStop> Stops = { FSlateGradientStop(FVector2D(0.0, 0.0), Ink(TEXT("0B0605"))), FSlateGradientStop(FVector2D(Size.X * 0.5, 0.0), Ink(TEXT("22100A"))),
			FSlateGradientStop(FVector2D(Size.X, 0.0), Ink(TEXT("0B0605"))) };
		FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(), Stops, Orient_Vertical);
		// Embers going up.
		const double Now = FPlatformTime::Seconds();
		for (int32 Index = 0; Index < 64; ++Index)
		{
			const float Seed = FMath::Frac(FMath::Sin(Index * 12.9898f) * 43758.547f), Other = FMath::Frac(FMath::Sin(Index * 78.233f) * 24634.634f);
			const float Life = FMath::Frac(float(Now * (0.03 + 0.05 * Seed)) + Other);
			const FVector2D At(Size.X * (Seed + 0.03 * FMath::Sin(Now * 0.6 + Index)), Size.Y * (1.04 - 1.08 * Life));
			const float Wide = 2.f + 4.f * Other;
			FLinearColor Colour = FMath::Lerp(Ink(TEXT("FFB050")), Ink(TEXT("C03A10")), Life);
			Colour.A = 0.75f * FMath::Sin(Life * PI) * (0.55f + 0.45f * FMath::Sin(Now * 5.0 + Index * 2.1));
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2D(Wide, Wide), FSlateLayoutTransform(At)), White, ESlateDrawEffect::None, Colour);
		}
	}
	return SCompoundWidget::OnPaint(Args, Geometry, Clip, Out, Layer + 2, Style, bEnabled);
}

TSharedRef<SWidget> SAshenTitle::BuildTitle()
{
	// Laid out on A.D's own title, 846 by 897.
	TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas);
	auto Put = [&Canvas](const TCHAR* Name, float X, float Y, float Size, TFunction<float()> Turn)
	{
		TSharedRef<SImage> Image = SNew(SImage).Image(Picture(Name, Size)).RenderTransformPivot(FVector2D(0.5, 0.5));
		if (Turn)
		{
			Image->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([Turn] { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(Turn()))); }));
		}
		Canvas->AddSlot().Anchors(FAnchors(0.f, 0.f)).Offset(FMargin(X, Y, Size, Size)).Alignment(FVector2D(0.5, 0.5))[Image];
	};
	Canvas->AddSlot().Anchors(FAnchors(0.f, 0.f)).Offset(FMargin(423.f, 449.f, 736.f, 817.f)).Alignment(FVector2D(0.5, 0.5))[SNew(SImage).Image(Plate(5))];
	Put(TEXT("title_port"), 423.f, 408.f, 344.f, [] { return float(-0.22 * FPlatformTime::Seconds()); });
	Put(TEXT("title_ring"), 423.f, 408.f, 750.f, nullptr);
	Put(TEXT("title_logo"), 423.f, 395.f, 821.f, nullptr);
	TSharedRef<STextBlock> Start = Say(TEXT("CLICK  TO  START"), 24, Gold);
	Start->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([] { FLinearColor Colour = Gold; Colour.A = 0.62f + 0.38f * FMath::Sin(FPlatformTime::Seconds() * 2.4); return FSlateColor(Colour); }));
	Canvas->AddSlot().Anchors(FAnchors(0.f, 0.f)).AutoSize(true).Offset(FMargin(423.f, 778.f, 0.f, 0.f)).Alignment(FVector2D(0.5, 0.5))[Start];
	return SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SBox).WidthOverride(846.f).HeightOverride(897.f)[Canvas]];
}

TSharedRef<SWidget> SAshenTitle::BuildVault()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < UAshenGame::SlotCount && Game.IsValid(); ++Index)
	{
		const FAshenCharacter& Who = Game->Account().Heroes[Index];
		TSharedRef<SVerticalBox> Inside = SNew(SVerticalBox);
		Inside->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 16.f, 0.f, 4.f)[Say(FString::Printf(TEXT("FILE %d"), Index + 1), 11, Faint)];
		if (Who.Used)
		{
			const FAshenPathRow Path = Who.Path.IsNone() ? FAshenPathRow() : AshenData::Row<FAshenPathRow>(TEXT("DT_Paths"), Who.Path);
			Inside->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 26.f, 0.f, 2.f)[Say(Who.Name, 24, Gold)];
			Inside->AddSlot().AutoHeight().HAlign(HAlign_Center)[Say(Path.DisplayName.IsEmpty() ? AshenStyle::Said(Who.HeroClass) : Path.DisplayName, 15, Amber)];
			Inside->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 22.f)[Say(AshenStyle::Said(Who.HeroClass), 11, Faint)];
			TSharedRef<SHorizontalBox> Facts = SNew(SHorizontalBox);
			auto Fact = [&Facts](const TCHAR* Name, const FString& Value)
			{
				Facts->AddSlot().FillWidth(1.f).HAlign(HAlign_Center)
				[
					SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(Name, 10, Faint, false)]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(Value, 17, Pale)]
				];
			};
			Fact(TEXT("LEVEL"), FString::FromInt(FMath::Max(Who.Level, 1)));
			Fact(TEXT("FLOOR"), FString::FromInt(Who.DeepestFloor));
			Fact(TEXT("CINDERS"), FString::FromInt(Who.Gold));
			Inside->AddSlot().AutoHeight().Padding(8.f, 0.f)[Facts];
			Inside->AddSlot().FillHeight(1.f)[SNew(SBox)];
			Inside->AddSlot().AutoHeight().Padding(26.f, 0.f, 26.f, 8.f)[Press(TEXT("Continue"), 2, [this, Index] { Game->SelectHero(Index); Begin(); })];
			Inside->AddSlot().AutoHeight().Padding(26.f, 0.f, 26.f, 26.f)
			[
				Press(Say(Deleting == Index ? TEXT("Click again to erase for good") : TEXT("Delete"), 10, Deleting == Index ? Ink(TEXT("FF7A5A")) : Faint, false), 0, [this, Index]
				{
					if (Deleting == Index)
					{
						Game->DeleteHero(Index);
						Deleting = INDEX_NONE;
					}
					else
					{
						Deleting = Index;
					}
					Go(EAshenDoor::Vault);
				})
			];
		}
		else
		{
			Inside->AddSlot().FillHeight(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(TEXT("Empty vault"), 19, Amber)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)[Say(TEXT("A new hero waits here"), 11, Faint, false)]
			];
			Inside->AddSlot().AutoHeight().Padding(26.f, 0.f, 26.f, 40.f)[Press(TEXT("+   New hero"), 1, [this, Index]
			{
				Slot = Index;
				Person = FAshenPerson();
				Person.Shaped = true;
				Called.Reset();
				Calling = NAME_None;
				Go(EAshenDoor::Person);
			})];
		}
		Row->AddSlot().AutoWidth().Padding(14.f, 0.f)[SNew(SBox).WidthOverride(286.f).HeightOverride(430.f)[SNew(SBorder).BorderImage(Plate(6)).Padding(0.f)[Inside]]];
	}
	TSharedRef<SHorizontalBox> Foot = SNew(SHorizontalBox);
	Foot->AddSlot().AutoWidth().Padding(6.f)[Press(TEXT("Title screen"), 0, [this] { Go(EAshenDoor::Title); })];
	if (Game.IsValid() && Game->HasChosen())
	{
		Foot->AddSlot().AutoWidth().Padding(6.f)[Press(TEXT("Back to town"), 0, [this] { OnLeave.ExecuteIfBound(); })];
	}
	return SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(TEXT("ASHEN   DESCENT"), 30, Ink(TEXT("F2A64A")))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 6.f)[SNew(STextBlock).Text(FText::FromString(TEXT("\u25C6   \u25C7   \u25C6   \u25C7   \u25C6")))
			.Font(AshenStyle::Font(TEXT("\u2694"), true, 14)).ColorAndOpacity(Ink(TEXT("A06A2A")))]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 22.f)[Say(TEXT("The Vault"), 20, Gold)]
		+ SVerticalBox::Slot().AutoHeight()[Row]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 22.f, 0.f, 0.f)[Foot]
	];
}

TSharedRef<SWidget> SAshenTitle::Page(const FString& Heading, const FString& Under, TSharedRef<SWidget> Choices, float Width, TSharedRef<SWidget> Foot)
{
	return SNew(SVerticalBox)
	+ SVerticalBox::Slot().AutoHeight()
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink(TEXT("0D0705"), 0.92f)).Padding(FMargin(34.f, 16.f))
		[
			SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[Say(Heading, 26, Gold)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(24.f, 0.f, 0.f, 5.f)[Say(Under, 12, Amber, false)]
		]
	]
	+ SVerticalBox::Slot().FillHeight(1.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 22.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)[Press(TEXT("Full figure"), bNear ? 0 : 1, [this] { bNear = false; OnNear.ExecuteIfBound(0.f); Go(Door); })]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)[Press(TEXT("Face"), bNear ? 1 : 0, [this] { bNear = true; OnNear.ExecuteIfBound(1.f); Go(Door); })]
			+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 4.f).VAlign(VAlign_Center)[Say(TEXT("Drag to turn"), 10, Faint, false)]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(Width)[SNew(SBorder).BorderImage(Plate(5)).Padding(FMargin(20.f, 14.f))[Choices]]
		]
	]
	+ SVerticalBox::Slot().AutoHeight()
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink(TEXT("0D0705"), 0.92f)).Padding(FMargin(34.f, 12.f))[Foot]
	];
}

TSharedRef<SWidget> SAshenTitle::BuildPerson()
{
	TSharedRef<SScrollBox> List = SNew(SScrollBox);
	auto Head = [&List](const FString& Text) { List->AddSlot().Padding(0.f, 14.f, 0.f, 6.f)[Say(Text, 15, Amber)]; };
	auto Choose = [this, &List](const TArray<FString>& Names, int32 Current, float Wide, TFunction<void(int32)> Take)
	{
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).PreferredSize(424.f);
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			Wrap->AddSlot().Padding(0.f, 0.f, 6.f, 6.f)[SNew(SBox).WidthOverride(Wide)[Press(Names[Index], Index == Current ? 1 : 0, [this, Take, Index] { Take(Index); Go(EAshenDoor::Person); })]];
		}
		List->AddSlot()[Wrap];
	};
	auto Swatches = [this, &List](const TCHAR* const* Codes, int32 Count, int32 Current, TFunction<void(int32)> Take)
	{
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).PreferredSize(424.f);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Wrap->AddSlot().Padding(0.f, 0.f, 7.f, 7.f)
			[
				SNew(SBox).WidthOverride(34.f).HeightOverride(34.f)
				[
					SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0.f)).Cursor(EMouseCursor::Hand)
					.OnClicked_Lambda([this, Take, Index] { Take(Index); Go(EAshenDoor::Person); return FReply::Handled(); })
					[SNew(SBorder).BorderImage(Swatch(Codes[Index], Index == Current))]
				]
			];
		}
		List->AddSlot()[Wrap];
	};
	Head(TEXT("Name"));
	List->AddSlot()
	[
		SNew(SEditableTextBox).HintText(FText::FromString(TEXT("What are they called?"))).Text(FText::FromString(Called)).Font(AshenStyle::Font(true, 13))
		.OnTextChanged_Lambda([this](const FText& New) { Called = New.ToString().Left(20); })
	];
	Head(TEXT("Body"));
	Choose({ TEXT("Man"), TEXT("Woman") }, Person.Female ? 1 : 0, 134.f, [this](int32 Index)
	{
		if (Person.Female != (Index == 1))
		{
			// Each starts with a head of hair that suits them; any style may be worn by either.
			Person.Hair = Index == 1 ? 6 : 0;
			Person.Beard = 0;
		}
		Person.Female = Index == 1;
	});
	Head(TEXT("Build"));
	Choose({ TEXT("Lean"), TEXT("Even"), TEXT("Broad") }, Person.Build, 134.f, [this](int32 Index) { Person.Build = Index; });
	Head(TEXT("Face"));
	Choose({ TEXT("Steady"), TEXT("Bold"), TEXT("Keen"), TEXT("Veteran"), TEXT("Brawler"), TEXT("Weathered") }, Person.Face, 134.f, [this](int32 Index) { Person.Face = Index; });
	Head(TEXT("Skin"));
	Swatches(SkinTones, UE_ARRAY_COUNT(SkinTones), Person.Skin, [this](int32 Index) { Person.Skin = Index; });
	Head(TEXT("Hair"));
	Choose({ TEXT("Tousled"), TEXT("Cropped"), TEXT("Swept back"), TEXT("Hawk"), TEXT("Curls"), TEXT("Chin length"), TEXT("Long"), TEXT("Horse tail"), TEXT("Plait"), TEXT("Topknot"),
		TEXT("Shaved"), TEXT("Swept fringe") }, Person.Hair, 134.f, [this](int32 Index) { Person.Hair = Index; });
	Swatches(HairTones, UE_ARRAY_COUNT(HairTones), Person.HairColour, [this](int32 Index) { Person.HairColour = Index; });
	if (!Person.Female)
	{
		Head(TEXT("Beard"));
		Choose({ TEXT("None"), TEXT("Trimmed"), TEXT("Full"), TEXT("Plaited"), TEXT("Goatee"), TEXT("Moustache") }, Person.Beard, 134.f, [this](int32 Index) { Person.Beard = Index; });
	}

	TSharedRef<SHorizontalBox> Foot = SNew(SHorizontalBox)
	+ SHorizontalBox::Slot().AutoWidth()[Press(TEXT("Save files"), 0, [this] { Go(EAshenDoor::Vault); })]
	+ SHorizontalBox::Slot().AutoWidth().Padding(10.f, 0.f)[Press(TEXT("Surprise me"), 0, [this]
	{
		Person.Face = FMath::RandHelper(6);
		Person.Skin = FMath::RandHelper(UE_ARRAY_COUNT(SkinTones));
		Person.Hair = FMath::RandHelper(12);
		Person.HairColour = FMath::RandHelper(UE_ARRAY_COUNT(HairTones));
		Person.Female = FMath::RandBool();
		Person.Beard = Person.Female || FMath::RandBool() ? 0 : FMath::RandHelper(6);
		Person.Build = FMath::RandHelper(3);
		Go(EAshenDoor::Person);
	})]
	+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SBox)]
	+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(260.f)[Press(TEXT("Choose a calling"), 2, [this] { Go(EAshenDoor::Calling); })]];
	return Page(TEXT("Your hero"), TEXT("Shape them first. Their calling comes next."), List, 474.f, Foot);
}

void SAshenTitle::PickCalling(FName Path)
{
	Calling = Path;
	Go(EAshenDoor::Calling);
}

TSharedRef<SWidget> SAshenTitle::BuildCalling()
{
	TArray<FName> Names;
	TArray<FAshenPathRow> Paths;
	AshenData::Rows(TEXT("DT_Paths"), Names, Paths);
	const int32 Current = Names.IndexOfByKey(Calling);
	if (Current != INDEX_NONE)
	{
		Role = Paths[Current].Role;
	}
	else
	{
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			if (Paths[Index].Role == Role)
			{
				Calling = Names[Index];
				break;
			}
		}
	}

	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	struct FTab { const TCHAR* Key; const TCHAR* Name; const TCHAR* Under; };
	const FTab All[] = { { TEXT("T"), TEXT("Tank"), TEXT("Hold the line") }, { TEXT("D"), TEXT("Damage"), TEXT("End it quickly") }, { TEXT("H"), TEXT("Support"), TEXT("Keep them standing") } };
	for (const FTab& Tab : All)
	{
		const FString Key(Tab.Key);
		Tabs->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			Press(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(Tab.Name, 15, Role == Key ? Gold : Pale)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(Tab.Under, 10, Faint, false)], Role == Key ? 1 : 0, [this, Key] { Role = Key; Calling = NAME_None; Go(EAshenDoor::Calling); })
		];
	}
	auto Elements = [](const FAshenPathRow& Path)
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const FString& Element : Path.Elements)
		{
			Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
			[
				SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Say(TEXT("\u25C6"), 9, ElementColour(Element))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)[Say(Element, 11, ElementColour(Element), false)]
			];
		}
		return Row;
	};
	TSharedRef<SWrapBox> Cards = SNew(SWrapBox).PreferredSize(560.f);
	FAshenPathRow Chosen;
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const FAshenPathRow& Path = Paths[Index];
		if (Path.Role != Role)
		{
			continue;
		}
		const FName Name = Names[Index];
		if (Name == Calling)
		{
			Chosen = Path;
		}
		Cards->AddSlot().Padding(0.f, 0.f, 8.f, 8.f)
		[
			SNew(SBox).WidthOverride(264.f)
			[
				Press(SNew(SBox).WidthOverride(236.f)
				[
					SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Say(Path.DisplayName, 16, Gold)]
					+ SVerticalBox::Slot().AutoHeight()[Say(AshenStyle::Said(Path.HeroClass), 10, Faint, false)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)[Elements(Path)]
				], Name == Calling ? 1 : 0, [this, Name] { PickCalling(Name); })
			]
		];
	}
	const TMap<FString, FString> Attributes = { { TEXT("str"), TEXT("Strength") }, { TEXT("dex"), TEXT("Dexterity") }, { TEXT("vit"), TEXT("Vitality") }, { TEXT("ene"), TEXT("Energy") }, { TEXT("lck"), TEXT("Luck") } };
	FString Built;
	for (const FString& Each : Chosen.Recommended)
	{
		Built += (Built.IsEmpty() ? TEXT("") : TEXT(", ")) + Attributes.FindRef(Each);
	}
	const TCHAR* RoleName = Role == TEXT("T") ? TEXT("Tank") : Role == TEXT("D") ? TEXT("Damage") : TEXT("Support");
	const FString* Said = Words().Find(Chosen.DisplayName);
	TSharedRef<SScrollBox> Scroll = SNew(SScrollBox) + SScrollBox::Slot()[Cards];
	TSharedRef<SWidget> Body = SNew(SVerticalBox)
	+ SVerticalBox::Slot().AutoHeight()[Tabs]
	+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 12.f)[Scroll]
	+ SVerticalBox::Slot().AutoHeight()
	[
		SNew(SBorder).BorderImage(Plate(0)).Padding(FMargin(16.f, 12.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Say(FString::Printf(TEXT("%s  \u00B7  %s"), RoleName, *AshenStyle::Said(Chosen.HeroClass)), 10, Faint, false)]
			+ SVerticalBox::Slot().AutoHeight()[Say(Chosen.DisplayName, 24, Amber)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)[SNew(STextBlock).Text(FText::FromString(Said ? *Said : Chosen.Description)).Font(AshenStyle::Font(false, 12)).ColorAndOpacity(Pale).AutoWrapText(true)]
			+ SVerticalBox::Slot().AutoHeight()[Elements(Chosen)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Say(TEXT("Built on  ") + Built, 11, Faint, false)]
		]
	];
	TSharedRef<SHorizontalBox> Foot = SNew(SHorizontalBox)
	+ SHorizontalBox::Slot().AutoWidth()[Press(TEXT("Your hero"), 0, [this] { Go(EAshenDoor::Person); })]
	+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SBox)]
	+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(320.f)[Press(TEXT("Enter town as ") + Chosen.DisplayName, 2, [this, Chosen]
	{
		if (Game.IsValid() && Game->CreateHero(Slot, Chosen.HeroClass, Called.TrimStartAndEnd().IsEmpty() ? Chosen.DisplayName : Called))
		{
			Game->ShapeHero(Person, Calling);
			Begin();
		}
	})]];
	return Page(TEXT("Choose your calling"), TEXT("Your hero, dressed for the part."), Body, 612.f, Foot);
}

void SAshenTitle::Begin()
{
	OnBegin.ExecuteIfBound();
}

FReply SAshenTitle::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Door == EAshenDoor::Title && (Event.GetKey() == EKeys::Enter || Event.GetKey() == EKeys::SpaceBar))
	{
		Go(EAshenDoor::Vault);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SAshenTitle::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Door == EAshenDoor::Title)
	{
		Go(EAshenDoor::Vault);
		return FReply::Handled();
	}
	if (Door == EAshenDoor::Person || Door == EAshenDoor::Calling)
	{
		bTurning = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Handled();
}

FReply SAshenTitle::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	bTurning = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SAshenTitle::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (bTurning)
	{
		OnTurn.ExecuteIfBound(Event.GetCursorDelta().X);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void SAshenCard::Construct(const FArguments& Args)
{
	SetVisibility(EVisibility::HitTestInvisible);
	auto Shown = [this](const FLinearColor& Colour) { return TAttribute<FSlateColor>::CreateLambda([this, Colour] { FLinearColor Now = Colour; Now.A = Strength(); return FSlateColor(Now); }); };
	TSharedRef<STextBlock> Big = Say(Args._Heading, 44, Gold), Small = Say(Args._Under, 16, Pale), Line = Say(TEXT("\u25C7"), 12, Amber);
	for (const TSharedRef<STextBlock>& Each : { Big, Small })
	{
		Each->SetShadowOffset(FVector2D(2.0, 2.0));
		Each->SetShadowColorAndOpacity(TAttribute<FLinearColor>::CreateLambda([this] { return FLinearColor(0.f, 0.f, 0.f, 0.8f * Strength()); }));
	}
	Big->SetColorAndOpacity(Shown(Gold));
	Small->SetColorAndOpacity(Shown(Pale));
	Line->SetColorAndOpacity(Shown(Amber));
	ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 150.f, 0.f, 0.f)
	[
		SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Big]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f)[Line] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Small]
	];
	RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateLambda([this](double, float Passed) { Age += FMath::Min(Passed, 0.05f); Invalidate(EInvalidateWidgetReason::Paint); return EActiveTimerReturnType::Continue; }));
}

float SAshenCard::Strength() const
{
	return FMath::Clamp(FMath::Min(Age / 0.9f, (4.8f - Age) / 1.4f), 0.f, 1.f);
}
