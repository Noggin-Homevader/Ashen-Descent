#include "AshenSettings.h"

#include "AshenSave.h"
#include "AshenStyle.h"
#include "AshenUiOptions.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Scalability.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace AshenSet
{
	FLinearColor Tone(const TCHAR* Code) { return FLinearColor(FColor::FromHex(Code)); }
	const FLinearColor Gilt = Tone(TEXT("F2C640")), Words = Tone(TEXT("D8C490")), Faint = Tone(TEXT("8F8266"));

	/** 0 a choice, 1 under the pointer, 2 chosen, 3 the window, 4 a heading, 5 the way on, 6 the way on under the pointer, 7 a waiting key. */
	const FSlateBrush* Board(int32 Kind)
	{
		static const FSlateRoundedBoxBrush All[] = {
			FSlateRoundedBoxBrush(Tone(TEXT("17100B")), 5.f, Tone(TEXT("4A3820")), 1.2f), FSlateRoundedBoxBrush(Tone(TEXT("241910")), 5.f, Tone(TEXT("A8803C")), 1.4f),
			FSlateRoundedBoxBrush(Tone(TEXT("5A3512")), 5.f, Tone(TEXT("F0C040")), 1.6f), FSlateRoundedBoxBrush(Tone(TEXT("0F0A07")), 12.f, Tone(TEXT("8A6A30")), 2.f),
			FSlateRoundedBoxBrush(Tone(TEXT("1C130C")), 4.f, Tone(TEXT("3A2C1A")), 1.f), FSlateRoundedBoxBrush(Tone(TEXT("8A3A14")), 6.f, Tone(TEXT("E8C070")), 1.5f),
			FSlateRoundedBoxBrush(Tone(TEXT("B4541E")), 6.f, Tone(TEXT("FFE4A0")), 2.f), FSlateRoundedBoxBrush(Tone(TEXT("7A3A10")), 5.f, Tone(TEXT("FFE27A")), 2.f) };
		return &All[Kind];
	}

	TSharedRef<STextBlock> Say(const FString& Text, int32 Size, const FLinearColor& Colour, bool bBook = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(Text, bBook, Size)).ColorAndOpacity(Colour);
	}

	/** Kind: 0 a choice, 2 the chosen one, 5 the way on, 7 waiting for a key. */
	TSharedRef<SWidget> Press(TSharedRef<SWidget> Inside, int32 Kind, TFunction<void()> Action, const FMargin& Pad = FMargin(11.f, 5.f))
	{
		TSharedRef<SButton> Button = SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0.f)).IsFocusable(false)
			.Cursor(EMouseCursor::Hand).HAlign(HAlign_Fill).VAlign(VAlign_Fill).OnClicked_Lambda([Action] { Action(); return FReply::Handled(); });
		const TWeakPtr<SButton> Weak = Button;
		Button->SetContent(SNew(SBorder).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(Pad).BorderImage_Lambda([Weak, Kind]()
		{
			const TSharedPtr<SButton> Pinned = Weak.Pin();
			const bool bOver = Pinned.IsValid() && Pinned->IsHovered();
			return Kind == 5 ? Board(bOver ? 6 : 5) : Kind ? Board(Kind) : Board(bOver ? 1 : 0);
		})[Inside]);
		return Button;
	}

	TSharedRef<SWidget> Press(const FString& Label, int32 Kind, TFunction<void()> Action)
	{
		return Press(Say(Label, 11, Kind == 2 || Kind == 7 ? Gilt : Kind == 5 ? FLinearColor::White : Words), Kind, Action);
	}

	/** Where each part of the screen was last drawn, in the screen's own units. */
	FSlateRect Boxes[static_cast<int32>(AshenUi::EPart::Count)];
}

FSlateRect& AshenPartBox(int32 Part)
{
	return AshenSet::Boxes[Part];
}

void AshenUi::ApplyPicture()
{
	const FChoices& Now = Choices();
	if (Now.Quality >= 0)
	{
		// One notch at a time, because every change throws away a good deal of finished work.
		static int32 Last = -1;
		if (Last != Now.Quality)
		{
			Last = Now.Quality;
			Scalability::FQualityLevels Levels;
			Levels.SetFromSingleQualityLevel(Now.Quality);
			const float Kept = Scalability::GetQualityLevels().ResolutionQuality;
			Levels.ResolutionQuality = Kept;
			Scalability::SetQualityLevels(Levels);
		}
	}
	auto Set = [](const TCHAR* Name, float Value)
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		if (Variable && !FMath::IsNearlyEqual(Variable->GetFloat(), Value))
		{
			Variable->Set(Value, ECVF_SetByGameSetting);
		}
	};
	Set(TEXT("t.MaxFPS"), Now.Limit);
	Set(TEXT("r.VSync"), Now.bVSync ? 1.f : 0.f);
	if (!GIsEditor && GEngine)
	{
		if (UGameUserSettings* Mine = GEngine->GetGameUserSettings())
		{
			const EWindowMode::Type Mode = Now.Window == 0 ? EWindowMode::Fullscreen : Now.Window == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
			if (Mine->GetFullscreenMode() != Mode)
			{
				Mine->SetFullscreenMode(Mode);
				Mine->SetScreenResolution(Mode == EWindowMode::Windowed ? Mine->GetDesktopResolution() * 3 / 4 : Mine->GetDesktopResolution());
				Mine->ApplyResolutionSettings(false);
			}
		}
	}
}

void AshenUi::ApplyCursor(const UObject* World)
{
	UGameViewportClient* Viewport = World && World->GetWorld() ? World->GetWorld()->GetGameViewport() : nullptr;
	const FChoices& Now = Choices();
	if (!Viewport || !Now.Cursor)
	{
		// The computer's own again, once the game is next opened.
		return;
	}
	const FString Stem = FString::Printf(TEXT("Slate/Cursors/%s_%d_"), *FString(Cursors[Now.Cursor]).ToLower(), Now.CursorSize);
	Viewport->SetHardwareCursor(EMouseCursor::Default, *(Stem + TEXT("arrow")), FVector2D(3.0 / 32.0, 2.0 / 32.0));
	Viewport->SetHardwareCursor(EMouseCursor::Hand, *(Stem + TEXT("hand")), FVector2D(13.0 / 32.0, 2.0 / 32.0));
	Viewport->SetHardwareCursor(EMouseCursor::GrabHand, *(Stem + TEXT("grab")), FVector2D(0.5, 0.5));
}

void SAshenSettings::Construct(const FArguments& Args)
{
	using namespace AshenSet;
	Game = Args._Game;
	bBelow = Args._Below;
	Tab = Args._Tab;
	OnClose = Args._OnClose;
	OnChanged = Args._OnChanged;
	OnKeys = Args._OnKeys;
	OnArrange = Args._OnArrange;
	OnLeave = Args._OnLeave;
	ChildSlot
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor_Lambda([] { return FLinearColor(0.f, 0.f, 0.f, AshenUi::Choices().bSolid ? 0.9f : 0.5f); })
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(960.f).HeightOverride(760.f)
			[
				SNew(SBorder).BorderImage(Board(3)).Padding(FMargin(24.f, 16.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(TEXT("Options"), 24, Gilt, true)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 10.f)[SAssignNew(Tabs, SHorizontalBox)]
					+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(Page, SScrollBox) + SScrollBox::Slot().Padding(FMargin(4.f, 0.f, 12.f, 0.f))[SAssignNew(Body, SVerticalBox)]]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)[SAssignNew(Foot, SHorizontalBox)]
				]
			]
		]
	];
	Rebuild();
}

void SAshenSettings::Changed()
{
	AshenUi::Save();
	AshenUi::ApplyPicture();
}

void SAshenSettings::Rebuild()
{
	using namespace AshenSet;
	Tabs->ClearChildren();
	Foot->ClearChildren();
	Body->ClearChildren();
	const TCHAR* Names[] = { TEXT("Graphics"), TEXT("Screen"), TEXT("Sound"), TEXT("Gameplay"), TEXT("Interface"), TEXT("Keys") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		Tabs->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			Press(Say(Names[Index], 13, Index == Tab ? Gilt : Words, true), Index == Tab ? 2 : 0, [this, Index]
			{
				Tab = Index;
				Waiting.Reset();
				Leaving = INDEX_NONE;
				Page->ScrollToStart();
				Rebuild();
			}, FMargin(6.f, 7.f))
		];
	}
	switch (Tab)
	{
	case 0: BuildPicture(); break;
	case 1: BuildScreen(); break;
	case 2: BuildSound(); break;
	case 3: BuildPlay(); break;
	case 4: BuildInterface(); break;
	default: BuildKeys(); break;
	}
	auto Way = [this](const TCHAR* Name, int32 To)
	{
		// In the dungeon, a second press: what was found since town goes with it.
		const bool bAsk = Leaving == To;
		Foot->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)[Press(bAsk ? FString(Name) + (bBelow ? TEXT(": leaves this floor. Sure?") : TEXT(": sure?")) : FString(Name), bAsk ? 7 : 0, [this, To]
		{
			if ((bBelow || To == 2) && Leaving != To)
			{
				Leaving = To;
				Rebuild();
				return;
			}
			OnLeave.ExecuteIfBound(To);
		})];
	};
	Way(TEXT("Choose a hero"), 0);
	Way(TEXT("Title screen"), 1);
	Way(TEXT("Quit the game"), 2);
	Foot->AddSlot().FillWidth(1.f)[SNew(SBox)];
	Foot->AddSlot().AutoWidth()[Press(TEXT("Close"), 5, [this] { OnClose.ExecuteIfBound(); })];
}

void SAshenSettings::Section(const FString& Name)
{
	using namespace AshenSet;
	Body->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)[SNew(SBorder).BorderImage(Board(4)).Padding(FMargin(10.f, 4.f))[Say(Name, 12, Tone(TEXT("D4A017")), true)]];
}

void SAshenSettings::Line(const FString& Label, TSharedRef<SWidget> Control, const FString& Hint)
{
	using namespace AshenSet;
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Control];
	if (!Hint.IsEmpty())
	{
		Right->AddSlot().AutoHeight().Padding(2.f, 2.f, 0.f, 0.f)[SNew(STextBlock).Text(FText::FromString(Hint)).Font(AshenStyle::Font(false, 10)).ColorAndOpacity(Faint).AutoWrapText(true)];
	}
	Body->AddSlot().AutoHeight().Padding(8.f, 4.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 5.f, 0.f, 0.f)[SNew(SBox).WidthOverride(168.f)[Say(Label, 12, Words)]]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Right]
	];
}

void SAshenSettings::Pick(const FString& Label, const TArray<FString>& Names, int32 Current, TFunction<void(int32)> Take_, const FString& Hint, const TArray<FLinearColor>* Dots)
{
	using namespace AshenSet;
	TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(690.f);
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		TSharedRef<SHorizontalBox> Inside = SNew(SHorizontalBox);
		if (Dots)
		{
			Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
			[
				SNew(SBox).WidthOverride(12.f).HeightOverride(12.f)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity((*Dots)[Index])]
			];
		}
		Inside->AddSlot().AutoWidth()[Say(Names[Index], 11, Index == Current ? Gilt : Words)];
		Row->AddSlot().Padding(0.f, 0.f, 5.f, 5.f)[Press(Inside, Index == Current ? 2 : 0, [this, Take_, Index] { Take_(Index); Changed(); Rebuild(); })];
	}
	Line(Label, Row, Hint);
}

void SAshenSettings::Switch(const FString& Label, bool bNow, TFunction<void(bool)> Take_, const FString& Hint)
{
	Pick(Label, { TEXT("On"), TEXT("Off") }, bNow ? 0 : 1, [Take_](int32 Index) { Take_(Index == 0); }, Hint);
}

namespace AshenSet
{
	/** The engine's slider, with a bar that can be seen. */
	const FSliderStyle& Bar()
	{
		static const FSliderStyle Made = []
		{
			FSliderStyle Style = FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
			Style.SetBarThickness(5.f);
			const FSlateRoundedBoxBrush Rail(FLinearColor::White, 2.5f), Knob(FLinearColor::White, 7.f, FVector2D(14.0, 14.0));
			Style.SetNormalBarImage(Rail).SetHoveredBarImage(Rail).SetDisabledBarImage(Rail);
			Style.SetNormalThumbImage(Knob).SetHoveredThumbImage(Knob).SetDisabledThumbImage(Knob);
			return Style;
		}();
		return Made;
	}
}

void SAshenSettings::Slide(const FString& Label, float Least, float Most, float Step, TFunction<float()> Read, TFunction<void(float)> Take_, TFunction<FString(float)> Say_, const FString& Hint)
{
	using namespace AshenSet;
	Line(Label, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 6.f)
		[
			SNew(SSlider).MinValue(Least).MaxValue(Most).StepSize(Step).MouseUsesStep(true).IsFocusable(false).Cursor(EMouseCursor::Hand)
			.Style(&Bar()).SliderBarColor(Tone(TEXT("9A7A44"))).SliderHandleColor(Gilt)
			.Value_Lambda([Read] { return Read(); }).OnValueChanged_Lambda([this, Take_](float Value) { Take_(Value); AshenUi::ApplyPicture(); })
			.OnMouseCaptureEnd_Lambda([] { AshenUi::Save(); })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(74.f)[SNew(STextBlock).Font(AshenStyle::Font(false, 12)).ColorAndOpacity(Gilt).Text_Lambda([Read, Say_] { return FText::FromString(Say_(Read())); })]
		], Hint);
}

namespace AshenSet
{
	FString Hundredths(float Value) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100.f)); }
}

void SAshenSettings::BuildPicture()
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	Section(TEXT("Quality"));
	Pick(TEXT("Graphics"), { TEXT("As it is"), TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") }, Now.Quality + 1, [](int32 To) { AshenUi::Choices().Quality = To - 1; },
		TEXT("Shadows, light, water and leaves together. The first change takes a moment to settle."));
	Switch(TEXT("Auto smoothness"), Now.bSmooth, [](bool bOn) { AshenUi::Choices().bSmooth = bOn; }, TEXT("Gives up a little sharpness while a fight is heavy, and takes it back after."));
	Section(TEXT("Camera"));
	Slide(TEXT("Field of view"), 65.f, 115.f, 1.f, [] { return AshenUi::Choices().View; }, [](float To) { AshenUi::Choices().View = To; }, [](float Value) { return FString::Printf(TEXT("%.0f°"), Value); });
	Slide(TEXT("Distance"), 220.f, 1100.f, 20.f, [] { return AshenUi::Choices().Camera; }, [](float To) { AshenUi::Choices().Camera = To; }, [](float Value) { return FString::Printf(TEXT("%.1f m"), Value / 100.f); }, TEXT("The mouse wheel does this too."));
	Switch(TEXT("Shaking"), Now.bShake, [](bool bOn) { AshenUi::Choices().bShake = bOn; }, TEXT("Heavy blows shake the picture."));
	Section(TEXT("Effects"));
	Slide(TEXT("Particles"), 0.25f, 1.f, 0.05f, [] { return AshenUi::Choices().Particles; }, [](float To) { AshenUi::Choices().Particles = To; }, &AshenSet::Hundredths);
}

void SAshenSettings::BuildScreen()
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	Section(TEXT("Screen"));
	Pick(TEXT("Window"), { TEXT("Full screen"), TEXT("Without edges"), TEXT("Window") }, Now.Window, [](int32 To) { AshenUi::Choices().Window = To; },
		GIsEditor ? TEXT("Takes hold when the game is run by itself; inside Unreal, the Play button's own menu decides.") : TEXT(""));
	Slide(TEXT("Brightness"), 0.6f, 1.6f, 0.02f, [] { return AshenUi::Choices().Brightness; }, [](float To) { AshenUi::Choices().Brightness = To; }, &AshenSet::Hundredths);
	Slide(TEXT("Sharpness"), 0.5f, 1.f, 0.05f, [] { return AshenUi::Choices().Sharpness; }, [](float To) { AshenUi::Choices().Sharpness = To; }, &AshenSet::Hundredths, TEXT("Lower draws fewer dots, and runs faster."));
	Section(TEXT("Motion"));
	const TArray<int32> Limits = { 0, 30, 60, 90, 120, 144 };
	Pick(TEXT("Frame limit"), { TEXT("None"), TEXT("30"), TEXT("60"), TEXT("90"), TEXT("120"), TEXT("144") }, FMath::Max(Limits.Find(Now.Limit), 0), [Limits](int32 To) { AshenUi::Choices().Limit = Limits[To]; });
	Switch(TEXT("Vertical sync"), Now.bVSync, [](bool bOn) { AshenUi::Choices().bVSync = bOn; }, TEXT("Stops the picture tearing, at the cost of a little quickness."));
}

void SAshenSettings::BuildSound()
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	Section(TEXT("Volume"));
	Switch(TEXT("Music"), Now.bMusic, [](bool bOn) { AshenUi::Choices().bMusic = bOn; });
	Slide(TEXT(""), 0.f, 10.f, 1.f, [] { return float(AshenUi::Choices().Music); }, [](float To) { AshenUi::Choices().Music = FMath::RoundToInt(To); }, [](float Value) { return FString::Printf(TEXT("%.0f%%"), Value * 10.f); });
	Switch(TEXT("Effects"), Now.bSound, [](bool bOn) { AshenUi::Choices().bSound = bOn; });
	Slide(TEXT(""), 0.f, 10.f, 1.f, [] { return float(AshenUi::Choices().Sound); }, [](float To) { AshenUi::Choices().Sound = FMath::RoundToInt(To); }, [](float Value) { return FString::Printf(TEXT("%.0f%%"), Value * 10.f); });
	Slide(TEXT("Footsteps and armour"), 0.f, 10.f, 1.f, [] { return float(AshenUi::Choices().Feet); }, [](float To) { AshenUi::Choices().Feet = FMath::RoundToInt(To); }, [](float Value) { return FString::Printf(TEXT("%.0f%%"), Value * 10.f); });
	Slide(TEXT("Wind, water and fires"), 0.f, 10.f, 1.f, [] { return float(AshenUi::Choices().Around); }, [](float To) { AshenUi::Choices().Around = FMath::RoundToInt(To); }, [](float Value) { return FString::Printf(TEXT("%.0f%%"), Value * 10.f); });
}

void SAshenSettings::BuildPlay()
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	Section(TEXT("Combat"));
	Switch(TEXT("Auto attack"), Now.bAuto, [](bool bOn) { AshenUi::Choices().bAuto = bOn; }, TEXT("Swings by itself at any foe within reach ahead of you."));
	Pick(TEXT("Skills go"), { TEXT("Where I look"), TEXT("To the nearest foe") }, Now.bNearest ? 1 : 0, [](int32 To) { AshenUi::Choices().bNearest = To == 1; });
	Pick(TEXT("Raids and Guardians"), { TEXT("Measured"), TEXT("Hard"), TEXT("Merciless") }, FMath::Clamp(Now.Raids, 0, 2), [](int32 To) { AshenUi::Choices().Raids = To; });
	Pick(TEXT("Monsters take"), { TEXT("Fewer blows"), TEXT("A fair number"), TEXT("As many as in A.D") }, FMath::Clamp(Now.Grit, 0, 2), [](int32 To) { AshenUi::Choices().Grit = To; });
	Section(TEXT("Mouse"));
	Slide(TEXT("Speed"), 0.3f, 3.f, 0.05f, [] { return AshenUi::Choices().Mouse; }, [](float To) { AshenUi::Choices().Mouse = To; }, &AshenSet::Hundredths);
	Switch(TEXT("Up looks down"), Now.bInvert, [](bool bOn) { AshenUi::Choices().bInvert = bOn; });
	if (Game.IsValid() && Game->HasChosen())
	{
		Section(TEXT("Character"));
		Pick(TEXT("Body"), { TEXT("Male"), TEXT("Female") }, Game->Hero().Person.Female ? 1 : 0, [this](int32 To)
		{
			Game->Hero().Person.Female = To == 1;
			Game->Save();
			OnChanged.ExecuteIfBound();
		}, TEXT("Yours to change at any time. Kept with the hero."));
		Pick(TEXT("Weapon hand"), { TEXT("Right"), TEXT("Left") }, Now.bLeftHanded ? 1 : 0, [this](int32 To) { AshenUi::Choices().bLeftHanded = To == 1; OnChanged.ExecuteIfBound(); });
	}
}

void SAshenSettings::BuildInterface()
{
	using namespace AshenSet;
	AshenUi::FChoices& Now = AshenUi::Choices();
	TArray<FString> Colours, Vessels, Pointers, Marks, MarkNames;
	TArray<FLinearColor> Dots, MarkDots;
	for (const AshenUi::FColour& Each : AshenUi::Colours) { Colours.Add(Each.Name); Dots.Add(Tone(Each.Body)); }
	for (const TCHAR* Each : AshenUi::Vessels) { Vessels.Add(Each); }
	for (const TCHAR* Each : AshenUi::Cursors) { Pointers.Add(Each); }
	for (const TCHAR* Each : AshenUi::Markers) { Marks.Add(Each); }
	for (const AshenUi::FMarkerColour& Each : AshenUi::MarkerColours) { MarkNames.Add(Each.Name); MarkDots.Add(Tone(Each.Code)); }
	if (Game.IsValid() && Game->HasChosen())
	{
		MarkDots[0] = AshenUi::ClassColour(Game->Hero().HeroClass);
	}

	Section(TEXT("On the screen"));
	Slide(TEXT("Size"), 0.7f, 1.35f, 0.05f, [] { return AshenUi::Choices().Size; }, [](float To) { AshenUi::Choices().Size = To; }, &Hundredths);
	Line(TEXT("Layout"), SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)[Press(TEXT("Move things about"), 0, [this] { AshenUi::Save(); OnArrange.ExecuteIfBound(); })]
		+ SHorizontalBox::Slot().AutoWidth()[Press(TEXT("Put them back"), 0, [this] { for (FVector2f& Each : AshenUi::Choices().Moved) { Each = FVector2f::ZeroVector; } Changed(); Rebuild(); })]);
	Pick(TEXT("Colours"), { TEXT("Of the class"), TEXT("Ashen") }, Now.bClassColours ? 0 : 1, [](int32 To) { AshenUi::Choices().bClassColours = To == 0; });
	Pick(TEXT("Map"), { TEXT("Square"), TEXT("Round"), TEXT("Hidden") }, !Now.bMap ? 2 : Now.bRoundMap ? 1 : 0, [](int32 To) { AshenUi::Choices().bMap = To != 2; AshenUi::Choices().bRoundMap = To == 1; });
	Switch(TEXT("Damage panel"), Now.bDamage, [](bool bOn) { AshenUi::Choices().bDamage = bOn; }, TEXT("How much you deal each second, and with what."));
	Switch(TEXT("Combat numbers"), Now.bFloats, [](bool bOn) { AshenUi::Choices().bFloats = bOn; }, TEXT("Damage and healing rise off whoever it befalls."));
	Switch(TEXT("Turning pages"), Now.bPages, [](bool bOn) { AshenUi::Choices().bPages = bOn; }, TEXT("The Folio opens its cover and turns its leaves."));
	Switch(TEXT("First steps"), Now.bHints, [](bool bOn) { AshenUi::Choices().bHints = bOn; }, TEXT("Shows a new hero the way, one step at a time. It stops by itself at level 6."));
	Switch(TEXT("Solid panels"), Now.bSolid, [](bool bOn) { AshenUi::Choices().bSolid = bOn; }, TEXT("Nothing shows through."));

	Section(TEXT("Health and mana"));
	Pick(TEXT("Numbers"), { TEXT("Amounts"), TEXT("Percent"), TEXT("Hidden") }, static_cast<int32>(Now.Numbers), [](int32 To) { AshenUi::Choices().Numbers = static_cast<AshenUi::ENumbers>(To); });
	Pick(TEXT("Health vessel"), Vessels, Now.HealthVessel, [](int32 To) { AshenUi::Choices().HealthVessel = To; });
	Pick(TEXT("Health colour"), Colours, Now.Health, [](int32 To) { AshenUi::Choices().Health = To; }, FString(), &Dots);
	Pick(TEXT("Mana vessel"), Vessels, Now.ManaVessel, [](int32 To) { AshenUi::Choices().ManaVessel = To; });
	Pick(TEXT("Mana colour"), Colours, Now.Mana, [](int32 To) { AshenUi::Choices().Mana = To; }, FString(), &Dots);

	Section(TEXT("Pointer"));
	Pick(TEXT("Style"), Pointers, Now.Cursor, [this](int32 To) { AshenUi::Choices().Cursor = To; AshenUi::ApplyCursor(Game.Get()); }, Now.Cursor ? FString() : FString(TEXT("The computer's own comes back the next time the game starts.")));
	if (Now.Cursor)
	{
		Pick(TEXT("Size"), { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Largest") }, Now.CursorSize, [this](int32 To) { AshenUi::Choices().CursorSize = To; AshenUi::ApplyCursor(Game.Get()); });
	}

	Section(TEXT("Aim marker"));
	Pick(TEXT("Shape"), Marks, Now.Marker, [](int32 To) { AshenUi::Choices().Marker = To; }, TEXT("On the ground, where a skill would go, while foes are near."));
	Pick(TEXT("Colour"), MarkNames, Now.MarkerColour, [](int32 To) { AshenUi::Choices().MarkerColour = To; }, FString(), &MarkDots);
	Slide(TEXT("Size"), 0.5f, 1.5f, 0.05f, [] { return AshenUi::Choices().MarkerSize; }, [](float To) { AshenUi::Choices().MarkerSize = To; }, &Hundredths);
}

void SAshenSettings::BuildKeys()
{
	using namespace AshenSet;
	FString Group;
	TSharedPtr<SHorizontalBox> Pair;
	int32 Column = 0;
	for (const AshenUi::FDeed& Deed : AshenUi::Deeds)
	{
		if (Group != Deed.Group)
		{
			Group = Deed.Group;
			Section(Group);
			Column = 0;
		}
		if (Column % 2 == 0)
		{
			Body->AddSlot().AutoHeight().Padding(8.f, 2.f)[SAssignNew(Pair, SHorizontalBox)];
		}
		const FString Id = Deed.Id;
		const bool bAsked = Waiting == Id, bMoved = AshenUi::Choices().Keys.Contains(Id);
		Pair->AddSlot().FillWidth(1.f).Padding(Column % 2 ? 14.f : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Say(Deed.Name, 11, bMoved ? Gilt : Words)]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(132.f)[Press(bAsked ? FString(TEXT("Press a key…")) : AshenUi::KeyName(AshenUi::KeyFor(Deed.Id)), bAsked ? 7 : 0, [this, Id] { Waiting = Id; Rebuild(); })]]
		];
		if (++Column % 2 == 1)
		{
			// Until its neighbour comes, half the row stays its own.
			const bool bAlone = &Deed == &AshenUi::Deeds[UE_ARRAY_COUNT(AshenUi::Deeds) - 1] || FString((&Deed + 1)->Group) != Group;
			if (bAlone)
			{
				Pair->AddSlot().FillWidth(1.f).Padding(14.f, 0.f, 0.f, 0.f)[SNew(SBox)];
			}
		}
	}
	Section(TEXT("Always"));
	Line(TEXT("Mouse"), Say(TEXT("Look around. The wheel brings the camera nearer or farther."), 11, Words));
	Line(TEXT("I and Tab"), Say(TEXT("Open the bag as well."), 11, Words));
	Line(TEXT("Escape"), Say(TEXT("Closes this window, and leaves a key as it was."), 11, Words));
	Line(TEXT("Start over"), SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Press(TEXT("Put every key back"), 0, [this]
	{
		AshenUi::Choices().Keys.Reset();
		Waiting.Reset();
		Changed();
		OnKeys.ExecuteIfBound();
		Rebuild();
	})]);
}

bool SAshenSettings::Take(const FKey& Key)
{
	if (Waiting.IsEmpty())
	{
		return false;
	}
	AshenUi::FChoices& Now = AshenUi::Choices();
	const FKey Old = AshenUi::KeyFor(*Waiting);
	auto Give = [&Now](const FString& Id, const FKey& To)
	{
		if (AshenUi::Began(*Id) == To)
		{
			Now.Keys.Remove(Id);
		}
		else
		{
			Now.Keys.Add(Id, To.ToString());
		}
	};
	if (Key != EKeys::Escape && Key != Old)
	{
		for (const AshenUi::FDeed& Other : AshenUi::Deeds)
		{
			if (Waiting != Other.Id && AshenUi::KeyFor(Other.Id) == Key)
			{
				Give(Other.Id, Old);
			}
		}
		Give(Waiting, Key);
		Changed();
		OnKeys.ExecuteIfBound();
	}
	Waiting.Reset();
	Rebuild();
	return true;
}

FReply SAshenSettings::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Take(Event.GetKey()))
	{
		return FReply::Handled();
	}
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == AshenUi::KeyFor(TEXT("options")))
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SAshenSettings::OnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return Take(Event.GetEffectingButton()) ? FReply::Handled() : FReply::Unhandled();
}

void SAshenArrange::Construct(const FArguments& Args)
{
	using namespace AshenSet;
	OnClose = Args._OnClose;
	ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBorder).BorderImage(Board(3)).Padding(FMargin(22.f, 14.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Say(TEXT("Drag any framed part where you want it."), 13, Words, true)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 10.f)[Say(TEXT("Right-click a part to put it back."), 10, Faint)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Press(TEXT("Keep it so"), 5, [this] { AshenUi::Save(); OnClose.ExecuteIfBound(); })]
		]
	];
}

int32 SAshenArrange::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	static const FSlateRoundedBoxBrush Frame(FLinearColor(1.f, 0.8f, 0.3f, 0.10f), 6.f, FLinearColor(1.f, 0.8f, 0.3f, 0.9f), 1.5f);
	for (int32 Part = 0; Part < static_cast<int32>(AshenUi::EPart::Count); ++Part)
	{
		const FSlateRect& Box = AshenSet::Boxes[Part];
		if (Box.Right <= Box.Left)
		{
			continue;
		}
		FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(FVector2f(Box.Right - Box.Left, Box.Bottom - Box.Top), FSlateLayoutTransform(FVector2f(Box.Left, Box.Top))), &Frame,
			ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Held == Part ? 1.f : 0.75f));
		FSlateDrawElement::MakeText(Out, ++Layer, Geometry.ToPaintGeometry(FVector2f(160.f, 18.f), FSlateLayoutTransform(FVector2f(Box.Left + 6.f, Box.Top + 3.f))), FString(AshenUi::PartNames[Part]),
			FCoreStyle::GetDefaultFontStyle("Bold", 10), ESlateDrawEffect::None, AshenSet::Gilt);
	}
	return SCompoundWidget::OnPaint(Args, Geometry, Culling, Out, ++Layer, Style, bParentEnabled);
}

FReply SAshenArrange::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2f At = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()));
	Held = INDEX_NONE;
	float Least = MAX_flt;
	for (int32 Part = 0; Part < static_cast<int32>(AshenUi::EPart::Count); ++Part)
	{
		const FSlateRect& Box = AshenSet::Boxes[Part];
		const float Area = (Box.Right - Box.Left) * (Box.Bottom - Box.Top);
		// The smallest of those under the pointer.
		if (At.X >= Box.Left && At.X <= Box.Right && At.Y >= Box.Top && At.Y <= Box.Bottom && Area < Least)
		{
			Least = Area;
			Held = Part;
		}
	}
	if (Held == INDEX_NONE)
	{
		return FReply::Handled();
	}
	if (Event.GetEffectingButton() == EKeys::RightMouseButton)
	{
		AshenUi::Choices().Moved[Held] = FVector2f::ZeroVector;
		Held = INDEX_NONE;
		return FReply::Handled();
	}
	return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply SAshenArrange::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Held == INDEX_NONE || !HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	const FVector2f Size = FVector2f(Geometry.GetLocalSize());
	const FVector2f By = FVector2f(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - Geometry.AbsoluteToLocal(Event.GetLastScreenSpacePosition()));
	const FSlateRect& Box = AshenSet::Boxes[Held];
	// It stops at the edges of the screen.
	const float X = FMath::Clamp(By.X, -Box.Left, Size.X - Box.Right), Y = FMath::Clamp(By.Y, -Box.Top, Size.Y - Box.Bottom);
	AshenUi::Choices().Moved[Held] += FVector2f(Box.Left < 0.f || Box.Right > Size.X ? By.X : X, Box.Top < 0.f || Box.Bottom > Size.Y ? By.Y : Y) / Size;
	return FReply::Handled();
}

FReply SAshenArrange::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Held = INDEX_NONE;
	AshenUi::Save();
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SAshenArrange::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape)
	{
		AshenUi::Save();
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
