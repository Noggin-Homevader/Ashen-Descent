#include "AshenWarMap.h"

#include "AshenRaid.h"
#include "AshenStyle.h"
#include "AshenTown.h"
#include "AshenVoice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

FVector2D SAshenWarMap::Over = FVector2D::ZeroVector;
float SAshenWarMap::High = 300.f;
TWeakPtr<SAshenWarMap> SAshenWarMap::Open_;

namespace
{
	const FLinearColor Ink(0.86f, 0.80f, 0.68f), Faint(0.60f, 0.52f, 0.40f), Gilt(1.f, 0.74f, 0.32f), Night(0.012f, 0.009f, 0.007f, 0.93f);

	TSharedRef<STextBlock> Line(const FString& Text, int32 Size, const FLinearColor& Colour, bool bBold = false, float Wrap = 0.f)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(Text, bBold, Size)).ColorAndOpacity(Colour).WrapTextAt(Wrap);
	}
}

void SAshenWarMap::Construct(const FArguments& Args)
{
	Open_ = SharedThis(this);
	Game = Args._Game;
	Town = Args._Town;
	Eye = Args._Eye;
	OnPlan = Args._OnPlan;
	OnClose = Args._OnClose;
	Goal = Over;
	GoalHigh = High;
	if (Town.IsValid())
	{
		for (const AAshenTown::FBoardPiece& Each : Town->GetBoard())
		{
			const FAshenRaidDef* Def = FAshenRaidDef::Of(Each.Key);
			if (Def)
			{
				Spots.Add({ Each.Key, Def->Name, Each.At, 30.f, true });
			}
			else
			{
				Spots.Add({ Each.Key, AAshenTown::NameOf(FCString::Atoi(*Each.Key.ToString().Mid(1))), Each.At, 13.f, false });
			}
		}
	}
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 18.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Night).Padding(FMargin(26.f, 10.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Line(TEXT("The War Table of Caldrath"), 22, Gilt, true)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 0.f)[Line(TEXT("Point at a place to hear of it. Wheel to lean in, drag to look along the board, click a beast to plan. F or Esc to step back."), 10, Faint)]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0.f, 70.f, 26.f, 26.f)[SAssignNew(Card, SBox).WidthOverride(430.f)]
	];
	SetVisibility(EVisibility::Visible);
	Tell(NAME_None);
}

void SAshenWarMap::Tell(FName Key)
{
	Seen = Key;
	TSharedRef<SVerticalBox> Told = SNew(SVerticalBox);
	auto Add = [&Told](TSharedRef<SWidget> What, float Above = 0.f) { Told->AddSlot().AutoHeight().Padding(0.f, Above, 0.f, 0.f)[What]; };
	FLinearColor Edge = Faint;
	const float Wide = 396.f;
	if (const FAshenRaidDef* Raid = Key.IsNone() ? nullptr : FAshenRaidDef::Of(Key); Raid && Game.IsValid())
	{
		Edge = FLinearColor(FColor::FromHex(Raid->Colour));
		const bool bOpen = Game->RaidOpen(Key);
		const int32 Won = Game->RaidTierWon(Key), Wins = Game->Hero().RaidWins.FindRef(Key), Marks = Game->Hero().RaidMarks.FindRef(Key);
		if (UTexture2D* Picture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/Raids/%s.%s"), Raid->Key, Raid->Key), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Pictures.Emplace(Picture);
			TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
			Brush->SetResourceObject(Picture);
			Brush->ImageSize = FVector2D(150.0, 150.0);
			Brushes.Add(Brush);
			Told->AddSlot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(120.f).HeightOverride(120.f)[SNew(SImage).Image(Brush.Get())]]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(14.f, 4.f, 0.f, 0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Line(Raid->Name, 21, Edge, true)]
					+ SVerticalBox::Slot().AutoHeight()[Line(Raid->Title, 12, Gilt)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Line(FString::Printf(TEXT("%s, floor %d"), Raid->Where, Game->RaidFloor(Key)), 10, Ink)]
					+ SVerticalBox::Slot().AutoHeight()[Line(FString::Printf(TEXT("Its element is %s"), Raid->Element), 10, Ink)]
				]
			];
		}
		else
		{
			Add(Line(Raid->Name, 21, Edge, true));
			Add(Line(FString(Raid->Title) + TEXT("   ") + Raid->Where, 12, Gilt));
		}
		Add(Line(Raid->Tale, 10, Ink, false, Wide), 8.f);
		for (const TPair<const TCHAR*, const TCHAR*>& Each : Raid->Expect)
		{
			Add(Line(Each.Key, 10, Edge, true, Wide), 6.f);
			Add(Line(Each.Value, 9, Faint, false, Wide));
		}
		if (bOpen)
		{
			for (int32 Tier = 1; Tier <= 3; ++Tier)
			{
				const FAshenRaidTier& Face = FAshenRaidTier::Of(Key, Tier);
				const bool bMay = Won >= Tier - 1;
				Add(Line(FString::Printf(TEXT("%s: %s   %s"), FAshenRaidTier::Rank(Tier), Face.Title, Won >= Tier ? TEXT("won") : bMay ? TEXT("open") : TEXT("closed")), 10, bMay ? FLinearColor(FColor::FromHex(Face.Colour)) : Faint, true, Wide), Tier == 1 ? 10.f : 2.f);
			}
			Add(Line(FString::Printf(TEXT("Victories: %d.   %ss: %d of the %d a relic costs."), Wins, Raid->Mark, Marks, UAshenGame::RelicPrice), 9, Ink, false, Wide), 6.f);
			Add(Line(TEXT("Click to plan the attack"), 12, Gilt, true), 8.f);
		}
		else
		{
			Add(Line(FString::Printf(TEXT("Closed. Go deeper than floor %d in the dungeon and the way will be found."), Raid->Home), 10, Gilt, false, Wide), 8.f);
			Add(Line(TEXT("Click to read more"), 10, Faint), 4.f);
		}
	}
	else if (Key.ToString().StartsWith(TEXT("T")) && Key.ToString().Len() == 2)
	{
		const int32 Which = FCString::Atoi(*Key.ToString().Mid(1));
		FString Under;
		const FString Name = AAshenTown::NameOf(Which, &Under);
		Add(Line(Name, 21, Gilt, true));
		Add(Line(Under, 11, Ink, false, Wide), 2.f);
		Add(Line(FString::Printf(TEXT("The town above floors %d to %d."), Which * 20 + 1, Which * 20 + 20), 10, Faint, false, Wide), 6.f);
		Add(Line(Which == AAshenTown::Standing() ? TEXT("You are here.") : Which < AAshenTown::Standing() ? TEXT("You have come through it.") : TEXT("Further down than you have been."), 11, Which == AAshenTown::Standing() ? Gilt : Ink, true), 6.f);
	}
	else
	{
		Card->SetContent(SNullWidget::NullWidget);
		return;
	}
	Card->SetContent(SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Edge.CopyWithNewOpacity(.8f)).Padding(1.5f)
		[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Night).Padding(FMargin(15.f, 13.f))[Told]]);
}

bool SAshenWarMap::ToScreen(const FGeometry& Geometry, const FVector& World, FVector2D& Out) const
{
	const APlayerController* Player = Town.IsValid() ? UGameplayStatics::GetPlayerController(Town.Get(), 0) : nullptr;
	if (!Player || !UGameplayStatics::ProjectWorldToScreen(Player, World, Out, false))
	{
		return false;
	}
	int32 X = 0, Y = 0;
	Player->GetViewportSize(X, Y);
	Out = X > 0 && Y > 0 ? FVector2D(Out.X / X, Out.Y / Y) * FVector2D(Geometry.GetLocalSize()) : Out;
	return true;
}

void SAshenWarMap::Clamp()
{
	GoalHigh = FMath::Clamp(GoalHigh, 95.f, 330.f);
	// The nearer the board, the further one may go along it.
	const double Room = FMath::GetMappedRangeValueClamped(FVector2D(95.0, 330.0), FVector2D(125.0, 25.0), GoalHigh);
	Goal = Goal.GetClampedToMaxSize(Room);
}

void SAshenWarMap::Tick(const FGeometry& Geometry, const double Now, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, Now, DeltaTime);
	if (!Town.IsValid() || !Eye.IsValid())
	{
		return;
	}
	Over = FMath::Vector2DInterpTo(Over, Goal, DeltaTime, 8.f);
	High = FMath::FInterpTo(High, GoalHigh, DeltaTime, 8.f);
	Town->PlaceEye(Eye.Get(), Over, High);
	if (!bPoked)
	{
		FName Found;
		double Nearest = 1.e9;
		for (const FSpot& Each : Spots)
		{
			FVector2D At, Side;
			if (!bDrag && ToScreen(Geometry, Each.At, At) && ToScreen(Geometry, Each.At + Town->BoardRight() * Each.Wide, Side))
			{
				const double Far = FVector2D::Distance(At, Mouse), Reach = FMath::Max(FVector2D::Distance(At, Side), 24.0);
				if (Far < Reach && Far / Reach < Nearest)
				{
					Nearest = Far / Reach;
					Found = Each.Key;
				}
			}
		}
		if (Found != Seen)
		{
			if (!Found.IsNone())
			{
				AshenVoice::Play(Town.Get(), TEXT("ui"), 0.5f);
			}
			Tell(Found);
		}
	}
	Town->LiftPiece(Seen, DeltaTime);
}

int32 SAshenWarMap::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const float Beat = 0.75f + 0.25f * FMath::Sin(FPlatformTime::Seconds() * 3.4);
	for (const FSpot& Each : Spots)
	{
		FVector2D At, Side;
		if (!ToScreen(Geometry, Each.At, At) || !ToScreen(Geometry, Each.At + (Town.IsValid() ? Town->BoardRight() : FVector::RightVector) * Each.Wide, Side))
		{
			continue;
		}
		const bool bLit = Each.Key == Seen;
		const double Reach = FVector2D::Distance(At, Side);
		const FAshenRaidDef* Def = Each.bRaid ? FAshenRaidDef::Of(Each.Key) : nullptr;
		const FLinearColor Hue = Def ? FLinearColor(FColor::FromHex(Def->Colour)) : Gilt;
		TArray<FVector2f> Round;
		for (int32 Step = 0; Step <= 48; ++Step)
		{
			const double Angle = UE_DOUBLE_TWO_PI * Step / 48;
			Round.Add(FVector2f(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Reach * (bLit ? 1.04 : 1.0)));
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Round, ESlateDrawEffect::None, Hue.CopyWithNewOpacity(bLit ? Beat : 0.35f), true, bLit ? 3.f : 1.3f);
		// Its name, held at one size however near one leans.
		const FSlateFontInfo Font = AshenStyle::Font(true, bLit ? 15 : Each.bRaid ? 13 : 10);
		const float Half = Each.Name.Len() * (bLit ? 4.6f : Each.bRaid ? 4.f : 3.1f);
		const FVector2D Under = At + FVector2D(-Half, Reach + 3.0);
		FSlateDrawElement::MakeText(Out, Layer + 1, Geometry.ToPaintGeometry(FVector2D(420.0, 30.0), FSlateLayoutTransform(FVector2f(Under + FVector2D(1.5, 1.5)))), Each.Name, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.9f));
		FSlateDrawElement::MakeText(Out, Layer + 2, Geometry.ToPaintGeometry(FVector2D(420.0, 30.0), FSlateLayoutTransform(FVector2f(Under))), Each.Name, Font, ESlateDrawEffect::None, bLit ? FLinearColor::White : Each.bRaid ? Hue : Ink);
	}
	return SCompoundWidget::OnPaint(Args, Geometry, Cull, Out, Layer + 3, Style, bEnabled);
}

FReply SAshenWarMap::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::F || Key == EKeys::Escape || Key == EKeys::Tab || Key == EKeys::Q)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	const FVector2D Step = Key == EKeys::W || Key == EKeys::Up ? FVector2D(0.0, 1.0) : Key == EKeys::S || Key == EKeys::Down ? FVector2D(0.0, -1.0) : Key == EKeys::A || Key == EKeys::Left ? FVector2D(-1.0, 0.0)
		: Key == EKeys::D || Key == EKeys::Right ? FVector2D(1.0, 0.0) : FVector2D::ZeroVector;
	Goal += Step * 12.0;
	Clamp();
	return Step.IsZero() ? FReply::Unhandled() : FReply::Handled();
}

FReply SAshenWarMap::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Mouse = Pressed = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	bDrag = false;
	bMoved = false;
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this));
}

FReply SAshenWarMap::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	bPoked = false;
	Mouse = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (HasMouseCapture())
	{
		bMoved |= FVector2D::Distance(Mouse, Pressed) > 6.0;
		bDrag = bMoved;
		if (bDrag)
		{
			// The board goes with the hand.
			const double Each = 2.0 * High * FMath::Tan(FMath::DegreesToRadians(30.0)) / FMath::Max(Geometry.GetLocalSize().X, 1.0);
			const FVector2D By = FVector2D(Event.GetCursorDelta()) / FMath::Max(Geometry.Scale, 0.1f);
			Goal += FVector2D(-By.X, By.Y) * Each;
			Clamp();
			Over = Goal;
		}
	}
	return FReply::Handled();
}

FReply SAshenWarMap::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const bool bClick = HasMouseCapture() && !bMoved;
	bDrag = false;
	const FName Picked = Seen;
	if (bClick && FAshenRaidDef::Of(Picked))
	{
		AshenVoice::Play(Town.Get(), TEXT("page"), 0.7f);
		OnPlan.ExecuteIfBound(Picked);
	}
	return FReply::Handled().ReleaseMouseCapture();
}

FReply SAshenWarMap::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const float Was = GoalHigh;
	GoalHigh *= Event.GetWheelDelta() > 0.f ? 0.84f : 1.19f;
	GoalHigh = FMath::Clamp(GoalHigh, 95.f, 330.f);
	// It leans toward whatever is under the pointer.
	const FVector2D Off = (Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) - FVector2D(Geometry.GetLocalSize()) * 0.5) * FVector2D(1.0, -1.0) / FMath::Max(Geometry.GetLocalSize().X, 1.0);
	Goal += Off * 2.0 * FMath::Tan(FMath::DegreesToRadians(30.0)) * (Was - GoalHigh);
	Clamp();
	return FReply::Handled();
}

FCursorReply SAshenWarMap::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	return FCursorReply::Cursor(bDrag ? EMouseCursor::GrabHandClosed : FAshenRaidDef::Of(Seen) ? EMouseCursor::Hand : EMouseCursor::Default);
}

FString SAshenWarMap::Poke(const FString& What)
{
	const TSharedPtr<SAshenWarMap> Map = Open_.Pin();
	FString Verb, Rest;
	if (!Map || !What.Split(TEXT(" "), &Verb, &Rest))
	{
		return TEXT("no map");
	}
	Map->bPoked = true;
	if (Verb == TEXT("zoom"))
	{
		Map->GoalHigh = FCString::Atof(*Rest);
		Map->Clamp();
	}
	for (const FSpot& Each : Map->Spots)
	{
		if (Each.Key == FName(*Rest))
		{
			if (Verb == TEXT("plan"))
			{
				Map->OnPlan.ExecuteIfBound(Each.Key);
				return TEXT("planning ") + Each.Name;
			}
			Map->Goal = Map->Town->OnBoard(Each.At);
			Map->Clamp();
			Map->Tell(Each.Key);
			return Each.Name;
		}
	}
	return FString::Printf(TEXT("%d places"), Map->Spots.Num());
}
