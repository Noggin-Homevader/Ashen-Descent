#include "AshenHud.h"

#include "AshenStyle.h"
#include "AshenUiOptions.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	/** The colours of the web game's stylesheet. */
	FLinearColor Hex(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Color(FColor::FromHex(Code));
		Color.A = Alpha;
		return Color;
	}
}

/** Where each part of the screen was drawn, for the hands that move them. */
FSlateRect& AshenPartBox(int32 Part);

void SAshenHud::Construct(const FArguments& Args)
{
	SetVisibility(EVisibility::HitTestInvisible);
	for (const TCHAR* Name : { TEXT("PotionHP"), TEXT("PotionMP"), TEXT("Heart"), TEXT("Drop") })
	{
		FSlateBrush& Brush = Icons.AddDefaulted_GetRef();
		Brush.ImageSize = FVector2D(64.0, 64.0);
		Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			// The brush is the only thing holding the picture.
			Texture->AddToRoot();
			Brush.SetResourceObject(Texture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
}

void SAshenHud::Show(const FAshenHudState& NewState)
{
	State = NewState;
	for (const FAshenHudSkill& Skill : State.Skills)
	{
		Learn(Skill.Id);
	}
	for (const FAshenHudState::FBuff& Each : State.Buffs)
	{
		Learn(Each.Skill);
	}
}

void SAshenHud::Learn(FName Skill)
{
	if (!Skill.IsNone() && !SkillIcons.Contains(Skill))
	{
		TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
		Brush->ImageSize = FVector2D(64.0, 64.0);
		Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
		const FString Name = Skill.ToString();
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/Skills/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Texture->AddToRoot();
			Brush->SetResourceObject(Texture);
			Brush->DrawAs = ESlateBrushDrawType::Image;
		}
		SkillIcons.Add(Skill, Brush);
	}
}

int32 SAshenHud::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2D Screen = Geometry.GetLocalSize();
	const AshenUi::FChoices& Ui = AshenUi::Choices();
	const float K = FMath::Clamp(Screen.Y / 860.f, 0.6f, 2.f) * Ui.Size;
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// Each part of the screen can have been dragged somewhere else.
	FVector2f Shift(0.f, 0.f);
	FSlateRect Reach(MAX_flt, MAX_flt, -MAX_flt, -MAX_flt);
	int32 Now = INDEX_NONE;
	auto Part = [&](int32 To)
	{
		if (Now != INDEX_NONE)
		{
			AshenPartBox(Now) = Reach.Right > Reach.Left ? Reach : FSlateRect(0.f, 0.f, 0.f, 0.f);
		}
		Now = To;
		Shift = To == INDEX_NONE ? FVector2f::ZeroVector : Ui.Moved[To] * FVector2f(Screen);
		Reach = FSlateRect(MAX_flt, MAX_flt, -MAX_flt, -MAX_flt);
	};
	auto Place = [&](float X, float Y, float W, float H)
	{
		X += Shift.X;
		Y += Shift.Y;
		Reach = FSlateRect(FMath::Min(Reach.Left, X), FMath::Min(Reach.Top, Y), FMath::Max(Reach.Right, X + W), FMath::Max(Reach.Bottom, Y + H));
		return Geometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y)));
	};
	auto Box = [&](float X, float Y, float W, float H, const FLinearColor& Fill, float Radius = 0.f,
		const FLinearColor& Edge = FLinearColor::Transparent, float Border = 0.f)
	{
		const FSlateRoundedBoxBrush Brush(FLinearColor::White, Radius, Edge, Border);
		FSlateDrawElement::MakeBox(Out, ++Layer, Place(X, Y, W, H), &Brush, ESlateDrawEffect::None, Fill);
	};
	// Align: 0 starts at X, 0.5 is centred on it, 1 ends at it.
	auto Text = [&](const FString& What, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.5f)
	{
		if (What.IsEmpty())
		{
			return;
		}
		const int32 Points = FMath::Max(1, FMath::RoundToInt(Size * K));
		// Names and headings in A.D's lettering; figures and small print in a plain face.
		const bool bWords = Size >= 9.f && What.Len() > 3 && FChar::IsAlpha(What[0]);
		FSlateFontInfo Font = bWords && !AshenStyle::Face(true).IsEmpty() ? AshenStyle::Font(What, true, FMath::Max(Points, 10)) : FCoreStyle::GetDefaultFontStyle("Bold", Points);
		// A thin dark edge all round reads over anything, and is sharper than a shadow.
		Font.OutlineSettings = FFontOutlineSettings(FMath::Max(1, FMath::RoundToInt(Size * K * 0.09f)), FLinearColor(0.012f, 0.008f, 0.005f, 0.92f * Color.A));
		const FVector2D Extent = Measure->Measure(What, Font);
		X -= Extent.X * Align;
		FSlateDrawElement::MakeText(Out, ++Layer, Place(X, Y, Extent.X, Extent.Y), What, Font, ESlateDrawEffect::None, Color);
	};
	// A panel as a smith would make it: a dark field, a gilt rail, a thin inner line, and a stud at each corner.
	auto Frame = [&](float X, float Y, float W, float H, const FLinearColor& Fill, const FLinearColor& Rail, float Radius)
	{
		Box(X - 2.f * K, Y - 2.f * K, W + 4.f * K, H + 4.f * K, FLinearColor(0.f, 0.f, 0.f, 0.45f), Radius + 2.f * K);
		Box(X, Y, W, H, Fill, Radius, Rail, 2.f * K);
		Box(X + 1.f * K, Y + 1.f * K, W - 2.f * K, H * 0.42f, FLinearColor(1.f, 0.92f, 0.75f, 0.035f), Radius);
		Box(X + 3.5f * K, Y + 3.5f * K, W - 7.f * K, H - 7.f * K, FLinearColor::Transparent, FMath::Max(Radius - 3.f * K, 1.f), Rail.CopyWithNewOpacity(0.38f), FMath::Max(1.f, 0.8f * K));
		const float Stud = 6.5f * K;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float CX = Corner & 1 ? X + W - 1.5f * K : X + 1.5f * K, CY = Corner & 2 ? Y + H - 1.5f * K : Y + 1.5f * K;
			Box(CX - Stud / 2.f, CY - Stud / 2.f, Stud, Stud, FMath::Lerp(Rail, FLinearColor(1.f, 0.85f, 0.5f), 0.45f).CopyWithNewOpacity(1.f), Stud / 2.f, FLinearColor(0.02f, 0.012f, 0.006f, 1.f), 1.2f * K);
			Box(CX - Stud * 0.18f - 0.6f * K, CY - Stud * 0.18f - 0.8f * K, Stud * 0.36f, Stud * 0.36f, FLinearColor(1.f, 0.96f, 0.82f, 0.85f), Stud * 0.18f);
		}
	};
	auto Icon = [&](int32 Index, float X, float Y, float Side, float Bright)
	{
		if (Icons.IsValidIndex(Index) && Icons[Index].DrawAs != ESlateBrushDrawType::NoDrawType)
		{
			FSlateDrawElement::MakeBox(Out, ++Layer, Place(X, Y, Side, Side), &Icons[Index], ESlateDrawEffect::None, FLinearColor(Bright, Bright, Bright));
		}
	};

	const FLinearColor Own = AshenUi::ClassColour(State.HeroClass);
	const bool bOwn = Ui.bClassColours && !State.HeroClass.IsNone();
	const FLinearColor Panel = Hex(TEXT("141722"), Ui.bSolid ? 1.f : 0.92f), Edge = bOwn ? Own * 0.55f + FLinearColor(0.f, 0.f, 0.f, 0.5f) : Hex(TEXT("5A6478")), Trim = bOwn ? Own * 0.8f + FLinearColor(0.f, 0.f, 0.f, 0.2f) : Hex(TEXT("B8893C")),
		Gold = bOwn ? FMath::Lerp(Hex(TEXT("FFD78A")), Own, 0.55f) : Hex(TEXT("FFD78A")), Plain = Hex(TEXT("EFE6D2"));
	// Ten skill slots, keys 1 to 0, then the two potions.
	const float Slot = 46.f * K, Gap = 3.f * K, Pad = 6.f * K, Divide = 12.f * K;
	const int32 Slots = 10;
	const float BarW = (Slots + 2) * Slot + (Slots + 1) * Gap + Divide + 2.f * Pad;
	const float BarH = Slot + 2.f * Pad;
	const float Left = (Screen.X - BarW) / 2.f;
	const float BarY = Screen.Y - BarH - 8.f * K;

	Part(static_cast<int32>(AshenUi::EPart::Bar));
	static const TCHAR* SlotIds[] = { TEXT("s1"), TEXT("s2"), TEXT("s3"), TEXT("s4"), TEXT("s5"), TEXT("s6"), TEXT("s7"), TEXT("s8"), TEXT("s9"), TEXT("s10") };
	Frame(Left, BarY, BarW, BarH, Panel, Trim, 9.f * K);
	for (int32 Index = 0; Index < Slots + 2; ++Index)
	{
		const float X = Left + Pad + Index * (Slot + Gap) + (Index >= Slots ? Divide : 0.f), Y = BarY + Pad;
		Box(X, Y, Slot, Slot, Hex(TEXT("07080C")), 6.f * K, Hex(TEXT("5C4A2E")), 1.6f * K);
		Box(X + 2.5f * K, Y + 2.5f * K, Slot - 5.f * K, Slot - 5.f * K, Hex(TEXT("171A24")), 4.f * K, Hex(TEXT("000000"), 0.7f), 1.2f * K);
		Box(X + 3.5f * K, Y + 3.5f * K, Slot - 7.f * K, 1.2f * K, FLinearColor(1.f, 0.95f, 0.8f, 0.10f));
		if (Index >= Slots)
		{
			const int32 Potion = Index - Slots;
			const int32 Count = Potion == 0 ? State.HealthPotions : State.ManaPotions;
			Icon(Potion, X + 6.f * K, Y + 6.f * K, Slot - 12.f * K, Count > 0 ? 1.f : 0.3f);
			Text(AshenUi::KeyName(AshenUi::KeyFor(Potion == 0 ? TEXT("b1") : TEXT("b2"))).Left(4), X + 4.f * K, Y + 2.f * K, 8.f, Gold, 0.f);
			Text(FString::FromInt(Count), X + Slot - 3.f * K, Y + Slot - 15.f * K, 9.f, Plain, 1.f);
			continue;
		}
		if (State.Skills.IsValidIndex(Index) && !State.Skills[Index].Id.IsNone())
		{
			const FAshenHudSkill& Skill = State.Skills[Index];
			const bool bWaiting = Skill.Left > 0.f, bDry = State.Mana < Skill.Cost;
			if (const TSharedPtr<FSlateBrush>* Picture = SkillIcons.Find(Skill.Id); Picture && (*Picture)->DrawAs != ESlateBrushDrawType::NoDrawType)
			{
				const float Bright = bWaiting || bDry ? 0.3f : 1.f;
				FSlateDrawElement::MakeBox(Out, ++Layer, Place(X + 5.f * K, Y + 5.f * K, Slot - 10.f * K, Slot - 10.f * K), Picture->Get(),
					ESlateDrawEffect::None, FLinearColor(Bright, Bright, Bright));
			}
			Text(FString::FromInt(Skill.Cost), X + Slot - 3.f * K, Y + Slot - 14.f * K, 8.f, Hex(bDry ? TEXT("D0544A") : TEXT("8AB8FF")), 1.f);
			if (bWaiting)
			{
				const float Share = FMath::Clamp(Skill.Left / FMath::Max(Skill.Cooldown, 0.01f), 0.f, 1.f);
				Box(X, Y + Slot * (1.f - Share), Slot, Slot * Share, FLinearColor(0.f, 0.f, 0.f, 0.6f), 6.f * K);
				Text(FString::Printf(TEXT("%.0f"), FMath::CeilToFloat(Skill.Left)), X + Slot / 2.f, Y + 11.f * K, 14.f, FLinearColor::White);
			}
		}
		Text(AshenUi::KeyName(AshenUi::KeyFor(SlotIds[Index])).Left(4), X + 4.f * K, Y + 2.f * K, 8.f, Gold, 0.f);
	}

	// Health and mana, as glass globes of liquid or as rings, in whichever colours were chosen.
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
	// How wide a vessel is, from its top (0) to its foot (1), against its half height.
	auto Wide_ = [](int32 Kind, float V)
	{
		auto Round = [](float T) { return FMath::Sqrt(FMath::Max(1.f - FMath::Square(2.f * T - 1.f), 0.f)); };
		switch (Kind)
		{
		case 1: return V < 0.05f ? 0.36f : V < 0.30f ? 0.25f : FMath::Max(0.25f * (1.f - FMath::Square((V - 0.3f) / 0.7f)), 0.92f * Round((V - 0.3f) / 0.7f * 0.92f + 0.08f) * (V > 0.985f ? 0.8f : 1.f));
		case 2: return V < 0.06f ? 0.56f : V < 0.72f ? 0.46f : 0.46f * FMath::Sqrt(FMath::Max(1.f - FMath::Square((V - 0.72f) / 0.28f), 0.f));
		case 3: return V < 0.26f ? 0.22f + 0.50f * V / 0.26f : V < 0.62f ? 0.72f : 0.72f * (1.f - (V - 0.62f) / 0.38f);
		case 5: return V < 0.08f ? 0.22f + 0.30f * V / 0.08f : V < 0.18f ? 0.52f + 0.20f * (V - 0.08f) / 0.1f : V < 0.88f ? 0.66f : 0.78f;
		case 6: return V < 0.05f || V > 0.95f ? 0.78f : 0.07f + 0.62f * FMath::Pow(FMath::Abs(2.f * V - 1.f), 0.75f);
		default: return Round(V);
		}
	};
	auto Mesh_ = [&](int32 Kind, float Middle, float Y, float R, float Share, const FLinearColor& Light, const FLinearColor& Body, const FLinearColor& Deep, float Swell)
	{
		if (Share <= 0.f)
		{
			return;
		}
		const float Time = static_cast<float>(FPlatformTime::Seconds());
		const FSlateRenderTransform& Transform = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
		constexpr int32 Across = 14, Down = 40;
		TArray<FSlateVertex> Points;
		TArray<SlateIndex> Indices;
		for (int32 Row = 0; Row <= Down; ++Row)
		{
			const float V = FMath::Lerp(1.f - Share, 1.f, Row / static_cast<float>(Down));
			const float Half = R * Wide_(Kind, FMath::Clamp(V, 0.004f, 0.998f));
			FLinearColor Tone = V < 0.3f ? FMath::Lerp(Light, Body, V / 0.3f) : FMath::Lerp(Body, Deep, (V - 0.3f) / 0.7f);
			for (int32 Column = 0; Column <= Across; ++Column)
			{
				const float X = -FMath::Cos(UE_PI * Column / Across);
				const float Wave = Swell * FMath::Sin(X * 4.f + Time * 2.2f) * FMath::Max(1.f - Row / 5.f, 0.f);
				Points.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(Middle + X * Half, Y - R + 2.f * R * V + Wave) + Shift, FVector2f(0.f, 0.f),
					FMath::Lerp(Tone, Deep, FMath::Pow(FMath::Abs(X), 4.f) * 0.7f).ToFColor(true)));
			}
		}
		for (int32 Row = 0; Row < Down; ++Row)
		{
			for (int32 Column = 0; Column < Across; ++Column)
			{
				const SlateIndex A = Row * (Across + 1) + Column, B = A + Across + 1;
				Indices.Append({ A, static_cast<SlateIndex>(A + 1), B, B, static_cast<SlateIndex>(A + 1), static_cast<SlateIndex>(B + 1) });
			}
		}
		FSlateDrawElement::MakeCustomVerts(Out, ++Layer, White, Points, Indices, nullptr, 0, 0);
	};
	auto Rim = [&](int32 Kind, float Middle, float Y, float R, const FLinearColor& Color, float Thick)
	{
		TArray<FVector2f> Points;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (int32 Row = 0; Row <= 40; ++Row)
			{
				const float V = (Side ? 40 - Row : Row) / 40.f;
				Points.Add(FVector2f(Middle + (Side ? -1.f : 1.f) * R * Wide_(Kind, FMath::Clamp(V, 0.004f, 0.998f)), Y - R + 2.f * R * V) + Shift);
			}
		}
		Points.Add(FVector2f(Points[0]));
		FSlateDrawElement::MakeLines(Out, ++Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thick);
	};
	auto Orb = [&](float Middle, float Y, double Now, double Most, const AshenUi::FColour& Colour, int32 Sign, const FString& Extra, int32 Kind)
	{
		const float R = 58.f * K;
		const float Share = FMath::Clamp(Now / FMath::Max(Most, 1.0), 0.0, 1.0);
		if (Kind != 0 && Kind != 4)
		{
			Place(Middle - R, Y - R, 2.f * R, 2.f * R);
			const float In = R - 4.f * K;
			const FLinearColor Dark = Hex(TEXT("0B0D13"));
			Mesh_(Kind, Middle, Y, R - 1.f * K, 1.f, Hex(TEXT("232A38")), Dark, Dark, 0.f);
			Mesh_(Kind, Middle, Y, In, Share, Hex(Colour.Light), Hex(Colour.Body), Hex(Colour.Deep), Share < 0.999f ? 2.f * K : 0.f);
			Rim(Kind, Middle, Y, R, Trim, 3.f * K);
			if (Kind == 3)
			{
				// The crystal's facets.
				for (const float Side : { -0.3f, 0.3f })
				{
					FSlateDrawElement::MakeLines(Out, ++Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>{ FVector2f(Middle + Side * 0.4f * R, Y - R) + Shift, FVector2f(Middle + Side * R, Y - 0.48f * R) + Shift, FVector2f(Middle + Side * R, Y + 0.24f * R) + Shift, FVector2f(Middle, Y + R) + Shift },
						ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.22f), true, 1.5f * K);
				}
			}
			Icon(Sign, Middle - 11.f * K, Y + (Kind == 6 ? 18.f : Kind == 1 ? 12.f : -11.f) * K, 22.f * K, 0.9f);
		}
		else if (Box(Middle - R, Y - R, 2.f * R, 2.f * R, Panel, R, Trim, 3.f * K); Kind == 0)
		{
			const float In = R - 7.f * K;
			Box(Middle - In, Y - In, 2.f * In, 2.f * In, Hex(TEXT("090B10")), In);
			Mesh_(0, Middle, Y, In - 1.f * K, Share, Hex(Colour.Light), Hex(Colour.Body), Hex(Colour.Deep), Share < 0.999f ? 2.5f * K : 0.f);
			// The shine on the glass.
			Box(Middle - In * 0.55f, Y - In * 0.78f, In * 0.7f, In * 0.34f, FLinearColor(1.f, 1.f, 1.f, 0.16f), In * 0.17f);
			Box(Middle - In, Y - In, 2.f * In, 2.f * In, FLinearColor::Transparent, In, Hex(TEXT("2A1806")), 2.f * K);
			Icon(Sign, Middle - 13.f * K, Y - 13.f * K, 26.f * K, 0.9f);
		}
		else
		{
			Box(Middle - 30.f * K, Y - 30.f * K, 60.f * K, 60.f * K, Hex(TEXT("090B10")), 30.f * K);
			auto Arc = [&](float Part, const FLinearColor& Color)
			{
				TArray<FVector2f> Points;
				const int32 Steps = FMath::Max(2, FMath::CeilToInt(64 * Part));
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					const float Angle = -UE_HALF_PI + UE_TWO_PI * Part * Step / Steps;
					Points.Add(FVector2f(Middle + FMath::Cos(Angle) * 38.f * K, Y + FMath::Sin(Angle) * 38.f * K) + Shift);
				}
				FSlateDrawElement::MakeLines(Out, ++Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, 7.f * K);
			};
			Arc(1.f, Hex(Colour.Body, 0.18f));
			if (Share > 0.f)
			{
				Arc(Share, Hex(Colour.Body));
			}
			for (int32 Mark = 0; Mark < 16; ++Mark)
			{
				const float Angle = UE_TWO_PI * Mark / 16.f;
				Box(Middle + FMath::Cos(Angle) * 49.f * K - 2.f * K, Y + FMath::Sin(Angle) * 49.f * K - 2.f * K, 4.f * K, 4.f * K, Gold, 2.f * K);
			}
			Icon(Sign, Middle - 19.f * K, Y - 19.f * K, 38.f * K, 1.f);
		}
		if (Ui.Numbers == AshenUi::ENumbers::Hidden)
		{
			return;
		}
		const FString Label = (Ui.Numbers == AshenUi::ENumbers::Percent ? FString::Printf(TEXT("%.0f%%"), Share * 100.f)
			: FString::Printf(TEXT("%.0f / %.0f"), Now, Most)) + Extra;
		const float Wide = 100.f * K;
		Box(Middle - Wide / 2.f, Y + R + 4.f * K, Wide, 24.f * K, Panel, 8.f * K, Hex(TEXT("8A6A30")), 1.5f * K);
		Text(Label, Middle, Y + R + 8.f * K, 10.f, Plain);
	};
	const float OrbY = Screen.Y - 100.f * K;
	const FString Ward = State.Shield > 0.f ? FString::Printf(TEXT(" +%.0f"), State.Shield * FAshenMeter::Told) : FString();
	Part(static_cast<int32>(AshenUi::EPart::Health));
	Orb(FMath::Max(Left - 82.f * K, 62.f * K), OrbY, State.Health * FAshenMeter::Told, State.MaxHealth * FAshenMeter::Told, AshenUi::Colours[Ui.Health], 2, Ward, Ui.HealthVessel);
	Part(static_cast<int32>(AshenUi::EPart::Mana));
	Orb(FMath::Min(Left + BarW + 82.f * K, Screen.X - 62.f * K), OrbY, State.Mana, State.MaxMana, AshenUi::Colours[Ui.Mana], 3, FString(), Ui.ManaVessel);
	const int32 BarPart = static_cast<int32>(AshenUi::EPart::Bar);
	const FSlateRect BarReach = AshenPartBox(BarPart);
	Part(BarPart);
	Reach = BarReach;

	// Experience runs along the top of the bar.
	Box(Left, BarY - 9.f * K, BarW, 6.f * K, Hex(TEXT("0E1016"), 0.9f), 3.f * K);
	Box(Left, BarY - 9.f * K, FMath::Max(BarW * FMath::Clamp(State.Experience, 0.f, 1.f), 1.f), 6.f * K, Hex(TEXT("C89A3A")), 3.f * K);
	Text(FString::Printf(TEXT("Level %d%s"), State.Level, State.SkillPoints > 0 ? *FString::Printf(TEXT("  -  %d skill points (%s)"), State.SkillPoints, *AshenUi::KeyName(AshenUi::KeyFor(TEXT("skills")))) : TEXT("")),
		Left, BarY - 26.f * K, 9.f, Gold, 0.f);

	// What F would do here, on a plate above the bar.
	if (!State.Prompt.IsEmpty())
	{
		const float Wide = FMath::Max(280.f, 76.f + State.Prompt.Len() * 7.6f) * K, Y = BarY - 52.f * K, X = (Screen.X - Wide) / 2.f;
		Box(X, Y, Wide, 36.f * K, Hex(TEXT("18120C"), 0.94f), 9.f * K, Hex(TEXT("8A6A30")), 1.5f * K);
		Box(X + 8.f * K, Y + 6.f * K, 24.f * K, 24.f * K, Hex(TEXT("0E0A06")), 5.f * K, Gold, 1.5f * K);
		Text(AshenUi::KeyName(AshenUi::KeyFor(TEXT("interact"))).Left(3), X + 20.f * K, Y + 9.f * K, 11.f, Gold);
		Text(State.Prompt, X + Wide / 2.f + 14.f * K, Y + 9.f * K, 11.f, Plain);
	}

	const FSlateRect BarKept = Reach;
	// The chain of blows and the path's gauge, over the bar.
	const float Middle = Screen.X / 2.f;
	if (State.Gauge > 0.f || State.Combo > 0)
	{
		const float Y = BarY - 120.f * K, Wide = 190.f * K;
		const bool bFull = State.Gauge >= 100.f;
		Text(State.GaugeName + (bFull ? TEXT("  -  ready") : TEXT("")), Middle, Y - 17.f * K, 9.f, bFull ? Hex(TEXT("FFF2C0")) : Gold);
		Box(Middle - Wide / 2.f, Y, Wide, 8.f * K, Hex(TEXT("140F0A"), 0.9f), 4.f * K, bFull ? Hex(TEXT("FFE27A")) : Hex(TEXT("6A5434")), 1.5f * K);
		Box(Middle - Wide / 2.f + 1.5f * K, Y + 1.5f * K, FMath::Max((Wide - 3.f * K) * State.Gauge / 100.f, 1.f), 5.f * K, bFull ? Hex(TEXT("FFD27A")) : Hex(TEXT("C8682A")), 2.5f * K);
		for (int32 Pip = 0; Pip < 3; ++Pip)
		{
			const bool bLit = Pip < State.Combo;
			Box(Middle + (Pip - 1) * 18.f * K - 5.f * K, Y + 13.f * K, 10.f * K, 10.f * K, bLit ? (Pip == 2 ? Hex(TEXT("FFF2B0")) : Hex(TEXT("FFD27A"))) : Hex(TEXT("1A140E"), 0.9f), 5.f * K, Hex(TEXT("C8A86A")), 1.5f * K);
		}
	}
	// Blessings and their time, over the health globe.
	Reach = BarKept;
	Part(static_cast<int32>(AshenUi::EPart::Blessings));
	{
		// A.D's row of squares: the picture of the skill that gave it, how long is left, and a bar that empties.
		constexpr int32 Most = 12;
		const int32 Many = FMath::Min(State.Buffs.Num(), Most);
		const float Side = 34.f * K, Step = Side + 5.f * K, First = Middle - (Many * Step - 5.f * K) / 2.f, Y = BarY - 214.f * K;
		for (int32 Index = 0; Index < Many; ++Index)
		{
			const FAshenHudState::FBuff& Each = State.Buffs[Index];
			const FLinearColor Edging = Hex(Each.bGood ? TEXT("4FBF6A") : TEXT("E0563A"));
			const bool bEnding = Each.Left > 0.f && Each.Left < 3.f;
			const float X = First + Index * Step, Bright = bEnding ? 0.65f + 0.35f * FMath::Sin(FPlatformTime::Seconds() * 9.0) : 1.f;
			Box(X, Y, Side, Side, Hex(TEXT("17110B"), 0.95f), 6.f * K, Edging * Bright, 1.8f * K);
			const TSharedPtr<FSlateBrush> Picture = SkillIcons.FindRef(Each.Skill);
			if (Picture && Picture->DrawAs != ESlateBrushDrawType::NoDrawType)
			{
				FSlateDrawElement::MakeBox(Out, ++Layer, Place(X + 3.f * K, Y + 3.f * K, Side - 6.f * K, Side - 6.f * K), Picture.Get(), ESlateDrawEffect::None, FLinearColor(Bright, Bright, Bright));
			}
			else
			{
				Text(Each.Sign, X + Side / 2.f, Y + 5.f * K, 13.f, Edging * 0.5f + Plain * 0.5f);
			}
			if (Each.Left > 0.f)
			{
				Box(X + 3.f * K, Y + Side - 5.f * K, Side - 6.f * K, 3.f * K, Hex(TEXT("000000"), 0.6f));
				Box(X + 3.f * K, Y + Side - 5.f * K, FMath::Max((Side - 6.f * K) * FMath::Clamp(Each.Left / Each.Whole, 0.f, 1.f), 1.f), 3.f * K, Edging);
				Text(Each.Left >= 60.f ? FString::Printf(TEXT("%dm"), FMath::CeilToInt(Each.Left / 60.f)) : FString::FromInt(FMath::CeilToInt(Each.Left)), X + Side / 2.f, Y + Side - 19.f * K, 8.5f, FLinearColor::White);
			}
			Text(Each.Name, X + Side / 2.f, Y + Side + 1.f * K, 6.f, Plain);
		}
	}
	// Who is being fought.
	Part(static_cast<int32>(AshenUi::EPart::Foe));
	if (!State.Foe.IsEmpty())
	{
		const float Wide = 380.f * K, Y = 26.f * K;
		Text(State.Foe, Middle, Y - 17.f * K, 11.f, State.FoeColour);
		Box(Middle - Wide / 2.f, Y + 3.f * K, Wide, 13.f * K, Hex(TEXT("0E0806"), 0.92f), 4.f * K, Hex(TEXT("8A6A30")), 1.5f * K);
		Box(Middle - Wide / 2.f + 2.f * K, Y + 5.f * K, FMath::Max((Wide - 4.f * K) * FMath::Clamp(State.FoeHealth, 0.f, 1.f), 1.f), 9.f * K, Hex(TEXT("B0241A")), 3.f * K);
	}
	if (State.Boss.bOn)
	{
		const FAshenBossView& Boss = State.Boss;
		const float Wide = 640.f * K, X = Middle - Wide / 2.f, Y = 34.f * K;
		Text(Boss.Name, X, Y - 22.f * K, 13.f, Boss.Colour, 0.f);
		Text(FString::Printf(TEXT("Phase %d of %d%s"), Boss.Phase, Boss.Phases, Boss.bBerserk ? TEXT("  BERSERK") : Boss.bDown ? TEXT("  DOWN") : TEXT("")), X + Wide, Y - 18.f * K, 10.f, Boss.bDown ? Hex(TEXT("9AD0FF")) : Plain, 1.f);
		Box(X, Y, Wide, 18.f * K, Hex(TEXT("170C0C"), 0.95f), 4.f * K, Hex(TEXT("7A5F38")), 1.5f * K);
		Box(X + 2.f * K, Y + 2.f * K, FMath::Max((Wide - 4.f * K) * FMath::Clamp(Boss.Health, 0.f, 1.f), 1.f), 14.f * K, Hex(TEXT("C0301E")), 3.f * K);
		for (int32 Mark = 1; Mark < Boss.Phases; ++Mark)
		{
			Box(X + Wide * Mark / Boss.Phases - 1.f * K, Y + 1.f * K, 2.f * K, 16.f * K, Hex(TEXT("FFE2A0"), 0.8f));
		}
		Text(FString::Printf(TEXT("%.0f%%"), FMath::CeilToFloat(Boss.Health * 100.f)), Middle, Y + 1.f * K, 9.f, Plain);
		// Its stagger: full, it falls.
		if (Boss.bReels)
		{
			Box(X, Y + 21.f * K, Wide, 7.f * K, Hex(TEXT("0B1118"), 0.95f), 3.f * K, Hex(TEXT("31475C")), 1.f * K);
			Box(X + 1.f * K, Y + 22.f * K, FMath::Max((Wide - 2.f * K) * FMath::Clamp(Boss.Stagger, 0.f, 1.f), 1.f), 5.f * K, Boss.bDown ? Hex(TEXT("F2FBFF")) : Hex(TEXT("6AB8FF")), 2.5f * K);
		}
		if (Boss.Burden >= 0.f)
		{
			// What the field is doing to the hero.
			const float Long = 260.f * K, BX = Middle - Long / 2.f, BY = Y + 92.f * K;
			const bool bBad = Boss.Burden > 0.7f;
			const float Beat = bBad ? 0.5f + 0.5f * FMath::Sin(FPlatformTime::Seconds() * 10.0) : 0.f;
			Text(Boss.BurdenName, Middle, BY - 16.f * K, 10.f, FMath::Lerp(Plain, Hex(TEXT("FF6A4A")), Beat));
			Box(BX, BY, Long, 9.f * K, Hex(TEXT("0B0A10"), 0.95f), 4.f * K, Hex(TEXT("5A4A70")), 1.5f * K);
			Box(BX + 2.f * K, BY + 2.f * K, FMath::Max((Long - 4.f * K) * FMath::Clamp(Boss.Burden, 0.f, 1.f), 1.f), 5.f * K, FMath::Lerp(Boss.Colour, Hex(TEXT("FF4A2A")), Boss.Burden), 2.5f * K);
		}
		if (!Boss.Cast.IsEmpty())
		{
			const float Bar = 460.f * K, BX = Middle - Bar / 2.f, BY = Y + 56.f * K;
			const float Beat = Boss.bAnswer ? 0.5f + 0.5f * FMath::Sin(FPlatformTime::Seconds() * 9.0) : 0.f;
			Text(Boss.Cast, BX, BY - 20.f * K, 11.f, Plain, 0.f);
			Text(Boss.Tip, BX + Bar, BY - (Boss.bAnswer ? 23.f : 20.f) * K, Boss.bAnswer ? 13.f : 11.f, FMath::Lerp(Hex(TEXT("FFF2B0")), Hex(TEXT("FF9A5A")), Beat), 1.f);
			Box(BX, BY, Bar, 11.f * K, Hex(TEXT("1A120A"), 0.95f), 5.f * K, Hex(TEXT("C9893A")), 1.5f * K);
			Box(BX + 2.f * K, BY + 2.f * K, FMath::Max((Bar - 4.f * K) * Boss.CastShare, 1.f), 7.f * K, Hex(TEXT("F0902A")), 3.f * K);
			if (Boss.Broken >= 0.f)
			{
				// How much of the chant is left to break.
				Box(BX, BY + 14.f * K, Bar, 7.f * K, Hex(TEXT("0B1118"), 0.95f), 3.f * K, Hex(TEXT("31475C")), 1.f * K);
				Box(BX + 1.f * K, BY + 15.f * K, FMath::Max((Bar - 2.f * K) * (1.f - Boss.Broken), 1.f), 5.f * K, Hex(TEXT("6AB8FF")), 2.5f * K);
			}
		}
	}
	Part(INDEX_NONE);
	if (State.Bar >= 0.f)
	{
		if (!State.WorkTrade.IsEmpty())
		{
			// A bar for the work in hand: its trade and level, how far along it is, and for a fish the light to keep the hook in.
			const FLinearColor Hue(State.WorkHue);
			const bool bReel = State.Angling == 3, bBite = State.Angling == 2;
			const float Wide = 430.f * K, Tall = (bReel ? 92.f : 74.f) * K, Y = BarY - 214.f * K, X = Middle - Wide / 2.f;
			const float Beat = bBite ? 0.5f + 0.5f * FMath::Sin(FPlatformTime::Seconds() * 16.0) : 0.f;
			Box(X, Y, Wide, Tall, Panel, 9.f * K, FMath::Lerp(Hue * 0.8f, Hex(TEXT("FFD060")), Beat), 2.f * K);
			Text(State.BarName, X + 14.f * K, Y + 7.f * K, 12.f, bBite ? FMath::Lerp(Plain, Hex(TEXT("FFD060")), Beat) : Plain, 0.f);
			Text(FString::Printf(TEXT("%s  %d%s"), *State.WorkTrade, State.WorkLevel, State.bRichWater ? TEXT("   rich water") : TEXT("")), X + Wide - 14.f * K, Y + 9.f * K, 9.f, Hue, 1.f);
			const float BX = X + 14.f * K, Long = Wide - 28.f * K, BY = Y + 32.f * K;
			if (bReel)
			{
				Box(BX, BY, Long, 18.f * K, Hex(TEXT("0A1420"), 0.95f), 6.f * K, Hue * 0.5f, 1.5f * K);
				const bool bIn = FMath::Abs(State.FishPos - State.FishZone) < State.FishWide;
				Box(BX + Long * FMath::Clamp(State.FishZone - State.FishWide, 0.f, 1.f), BY + 2.f * K, Long * State.FishWide * 2.f, 14.f * K, FLinearColor(Hue.R, Hue.G, Hue.B, bIn ? 0.75f : 0.4f), 5.f * K);
				Box(BX + Long * State.FishPos - 3.f * K, BY - 3.f * K, 6.f * K, 24.f * K, Hex(bIn ? TEXT("FFF6D8") : TEXT("FF8A5A")), 3.f * K);
				Box(BX, BY + 25.f * K, Long, 7.f * K, Hex(TEXT("0A1420"), 0.95f), 3.f * K, Hue * 0.4f, 1.f * K);
				Box(BX + 1.f * K, BY + 26.f * K, FMath::Max((Long - 2.f * K) * State.Bar, 1.f), 5.f * K, Hex(State.Bar > 0.3f ? TEXT("7AE08A") : TEXT("F0703A")), 2.f * K);
			}
			else if (State.Angling == 1)
			{
				// Rings going out where the float lies.
				for (int32 Ring = 0; Ring < 3; ++Ring)
				{
					const float U = FMath::Frac(FPlatformTime::Seconds() * 0.5 + Ring / 3.f);
					Box(Middle - Long * 0.5f * U, BY + 5.f * K, Long * U, 4.f * K, FLinearColor(Hue.R, Hue.G, Hue.B, 0.55f * (1.f - U)), 2.f * K);
				}
			}
			else
			{
				Box(BX, BY, Long, 14.f * K, Hex(TEXT("0E0B08"), 0.95f), 6.f * K, Hue * 0.5f, 1.5f * K);
				Box(BX + 2.f * K, BY + 2.f * K, FMath::Max((Long - 4.f * K) * FMath::Clamp(State.Bar, 0.f, 1.f), 1.f), 10.f * K, bBite ? Hex(TEXT("FFD060")) : Hue, 4.f * K);
				for (int32 Mark = 1; Mark < 4; ++Mark)
				{
					Box(BX + Long * Mark / 4.f, BY + 2.f * K, 1.5f * K, 10.f * K, Hex(TEXT("000000"), 0.35f));
				}
			}
			Text(State.BarUnder, Middle, Y + Tall - 20.f * K, 9.f, Hex(TEXT("C8B890")));
		}
		const float Wide = 240.f * K, Y = BarY - 168.f * K;
		if (State.WorkTrade.IsEmpty())
		{
		Box(Middle - Wide / 2.f, Y, Wide, 34.f * K, Panel, 7.f * K, State.BarHue, 1.5f * K);
		Text(State.BarName, Middle, Y + 4.f * K, 9.f, Plain);
		Box(Middle - Wide / 2.f + 8.f * K, Y + 21.f * K, FMath::Max((Wide - 16.f * K) * FMath::Clamp(State.Bar, 0.f, 1.f), 1.f), 6.f * K, FMath::Lerp(State.BarHue, FLinearColor::White, 0.25f), 3.f * K);
		}
	}
	// The map: a part of the place's picture, the hero in its middle, ahead at the top.
	float Down = 16.f * K;
	const FAshenChart* Chart = State.Chart && State.Chart->Picture.IsValid() ? State.Chart.Get() : nullptr;
	/** Draws what of the world lies Reach about Centre into a box on the screen, and what is marked there. */
	auto Survey = [&](float X, float Y, float W, float H, const FVector2D& Centre, float Reach, bool bRound, bool bNames)
	{
		const FSlateRenderTransform& Transform = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
		const FVector2D Size = Chart->Bounds.GetSize();
		const float Per = FMath::Min(W, H) * 0.5f / Reach;
		const FVector2f Mid(X + W / 2.f, Y + H / 2.f);
		auto Spot = [&](const FVector2D& World) { return Mid + FVector2f(World.Y - Centre.Y, Centre.X - World.X) * Per; };
		TArray<FSlateVertex> Points;
		TArray<SlateIndex> Indices;
		const FColor Shade = Chart->bPhoto ? FColor(236, 214, 178) : FColor::White;
		auto Corner = [&](FVector2f At)
		{
			// Nothing is drawn past the picture's own edge.
			const FVector2D World(Centre.X - (At.Y - Mid.Y) / Per, Centre.Y + (At.X - Mid.X) / Per);
			const FVector2D Kept(FMath::Clamp(World.X, Chart->Bounds.Min.X, Chart->Bounds.Max.X), FMath::Clamp(World.Y, Chart->Bounds.Min.Y, Chart->Bounds.Max.Y));
			Points.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Spot(Kept) + Shift, FVector2f((Kept.Y - Chart->Bounds.Min.Y) / Size.Y, (Chart->Bounds.Max.X - Kept.X) / Size.X), Shade));
		};
		if (bRound)
		{
			constexpr int32 Sides = 56;
			Corner(Mid);
			for (int32 Side = 0; Side <= Sides; ++Side)
			{
				const float Angle = Side * UE_TWO_PI / Sides;
				Corner(Mid + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * W * 0.5f);
				if (Side > 0)
				{
					Indices.Append({ 0, static_cast<SlateIndex>(Side), static_cast<SlateIndex>(Side + 1) });
				}
			}
		}
		else
		{
			for (const FVector2f& Each : { FVector2f(X, Y), FVector2f(X + W, Y), FVector2f(X + W, Y + H), FVector2f(X, Y + H) })
			{
				Corner(Each);
			}
			Indices.Append({ 0, 1, 2, 0, 2, 3 });
		}
		FSlateBrush Whole;
		Whole.SetResourceObject(Chart->Picture.Get());
		Whole.ImageSize = FVector2D(64.0, 64.0);
		FSlateDrawElement::MakeCustomVerts(Out, ++Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(Whole), Points, Indices, nullptr, 0, 0, Chart->bPhoto ? ESlateDrawEffect::IgnoreTextureAlpha : ESlateDrawEffect::None);
		auto Holds = [&](const FVector2f& At, float Margin)
		{
			return bRound ? (At - Mid).Size() < W / 2.f - Margin : At.X > X + Margin && At.X < X + W - Margin && At.Y > Y + Margin && At.Y < Y + H - Margin;
		};
		const float Big = bNames ? 1.45f : 1.f;
		for (const FAshenChart::FMark& Each : Chart->Marks)
		{
			using M = FAshenChart::EMark;
			FVector2f At = Spot(Each.At);
			const bool bHeld = Holds(At, 5.f * K);
			// The way out and the great foe are pointed to from the edge.
			if (!bHeld && !bNames && (Each.What == M::Gate || Each.What == M::Boss))
			{
				const FVector2f Off = At - Mid;
				At = Mid + (bRound ? Off.GetSafeNormal() * (W / 2.f - 7.f * K) : Off * FMath::Min((W / 2.f - 7.f * K) / FMath::Max(FMath::Abs(Off.X), 1.f), (H / 2.f - 7.f * K) / FMath::Max(FMath::Abs(Off.Y), 1.f)));
			}
			else if (!bHeld)
			{
				continue;
			}
			static const TCHAR* Hues[] = { TEXT("FF4A32"), TEXT("FF3A5A"), TEXT("FFC24A"), TEXT("9AD0FF"), TEXT("7CDE8A"), TEXT("FFE2A0"), TEXT("C8A8FF"), TEXT("6AE0D0"), TEXT("FFD23A") };
			static const float Sizes[] = { 5.f, 10.f, 10.f, 8.f, 6.f, 7.f, 7.f, 8.f, 7.f };
			const int32 What = static_cast<int32>(Each.What);
			const float Dot = Sizes[What] * K * Big;
			const bool bSquare = Each.What == M::Shop || Each.What == M::Gate;
			Box(At.X - Dot / 2.f, At.Y - Dot / 2.f, Dot, Dot, Hex(Hues[What]), bSquare ? Dot * 0.22f : Dot / 2.f, Hex(TEXT("120C06")), 1.3f * K);
			if (bNames && !Each.Name.IsEmpty())
			{
				Text(Each.Name, At.X, At.Y + Dot * 0.6f, 8.5f, Hex(TEXT("FFF0CC")));
			}
		}
		// The hero: a dart pointing the way they face.
		const FVector2f Own = Spot(State.At) + Shift;
		const float Angle = FMath::DegreesToRadians(State.Facing), Far = K * (bNames ? 1.4f : 1.f);
		auto Tip = [&](float Ahead, float Aside) { return Own + FVector2f(FMath::Sin(Angle) * Ahead + FMath::Cos(Angle) * Aside, -FMath::Cos(Angle) * Ahead + FMath::Sin(Angle) * Aside) * Far; };
		TArray<FSlateVertex> Dart;
		for (const float Grow : { 1.45f, 1.f })
		{
			const FColor Hue = Grow > 1.f ? FColor(16, 12, 8) : FColor::White;
			for (const FVector2f& Each : { Tip(9.f * Grow, 0.f), Tip(-6.f * Grow, 6.f * Grow), Tip(-3.f * Grow, 0.f), Tip(-6.f * Grow, -6.f * Grow) })
			{
				Dart.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Each, FVector2f::ZeroVector, Hue));
			}
		}
		FSlateDrawElement::MakeCustomVerts(Out, ++Layer, White, Dart, { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 }, nullptr, 0, 0);
	};
	Part(static_cast<int32>(AshenUi::EPart::Map));
	if (Ui.bMap && Chart)
	{
		const bool bRound = Ui.bRoundMap;
		const float Side = 190.f * K, X0 = Screen.X - Side - 18.f * K, Y0 = 18.f * K;
		if (bRound)
		{
			Box(X0 - 7.f * K, Y0 - 7.f * K, Side + 14.f * K, Side + 14.f * K, FLinearColor(0.f, 0.f, 0.f, 0.45f), Side / 2.f + 7.f * K);
			Box(X0 - 5.f * K, Y0 - 5.f * K, Side + 10.f * K, Side + 10.f * K, Hex(TEXT("0A0806"), Ui.bSolid ? 1.f : 0.72f), Side / 2.f + 5.f * K, Trim, 2.4f * K);
		}
		else
		{
			Frame(X0 - 6.f * K, Y0 - 6.f * K, Side + 12.f * K, Side + 12.f * K, Hex(TEXT("0A0806"), Ui.bSolid ? 1.f : 0.72f), Trim, 7.f * K);
		}
		Survey(X0, Y0, Side, Side, State.At, State.bInTown ? 2000.f : State.bRaid ? 3700.f : 1750.f, bRound, false);
		Text(State.MapName, X0 + Side / 2.f, Y0 + Side + 8.f * K, 9.f, Gold);
		if (!State.MapNote.IsEmpty())
		{
			Text(State.MapNote, X0 + Side / 2.f, Y0 + Side + 24.f * K, 9.f, Hex(TEXT("D8C9A8")));
		}
		Down = Y0 + Side + (State.MapNote.IsEmpty() ? 32.f : 48.f) * K;
	}
	// Quests taken.
	Part(static_cast<int32>(AshenUi::EPart::Quests));
	for (int32 Index = 0; Index < State.Quests.Num() && Index < 6; ++Index)
	{
		const FAshenHudState::FTask& Each = State.Quests[Index];
		const bool bDone = Each.Done >= Each.Need;
		const float Wide = 236.f * K, X = Screen.X - Wide - 18.f * K;
		Frame(X, Down, Wide, 40.f * K, Hex(TEXT("140D08"), 0.86f), bDone ? Hex(TEXT("5A8A4A")) : Hex(TEXT("7A5E36")), 5.f * K);
		Text(Each.Title, X + 9.f * K, Down + 4.f * K, 9.f, bDone ? Hex(TEXT("9BE39B")) : Gold, 0.f);
		Text(bDone ? FString(TEXT("Return to the guild")) : FString::Printf(TEXT("%s   %d/%d"), *Each.Goal, Each.Done, Each.Need), X + 9.f * K, Down + 20.f * K, 7.5f, Plain, 0.f);
		Down += 48.f * K;
	}

	Part(static_cast<int32>(AshenUi::EPart::Hero));
	Text(State.Hero, 18.f * K, 14.f * K, 13.f, Gold, 0.f);
	Text(FString::Printf(TEXT("%d Cinders"), State.Gold), 18.f * K, 36.f * K, 11.f, Plain, 0.f);
	Text(State.Weapon, 18.f * K, 56.f * K, 9.f, Plain, 0.f);
	Part(INDEX_NONE);
	// A.D's damage panel, at the foot of the screen on the left.
	const FAshenMeter& Meter = FAshenMeter::Of();
	if (Ui.bDamage && !State.bInTown && Meter.Total > 0.f)
	{
		const int32 Rows = FMath::Min(Meter.Sources.Num(), 6);
		const float Wide = 214.f * K, Tall = (94.f + Rows * 21.f) * K, X = 14.f * K, Y = Screen.Y - Tall - 14.f * K;
		Frame(X, Y, Wide, Tall, Hex(TEXT("17110B"), Ui.bSolid ? 1.f : 0.88f), Hex(TEXT("7A5E36")), 7.f * K);
		Text(TEXT("Damage a second"), X + 10.f * K, Y + 8.f * K, 9.f, Hex(TEXT("D9A83A")), 0.f);
		Text(FAshenMeter::Count(Meter.Live), X + Wide - 10.f * K, Y + 3.f * K, 14.f, Hex(TEXT("FFD78A")), 1.f);
		Box(X + 1.f * K, Y + 30.f * K, Wide - 2.f * K, 1.f * K, Hex(TEXT("4A3A22")));
		const TPair<const TCHAR*, FString> Lines[] = { { TEXT("Average"), FAshenMeter::Count(Meter.Average) }, { TEXT("Peak"), FAshenMeter::Count(Meter.Peak) }, { TEXT("Total"), FAshenMeter::Count(Meter.Total) },
			{ TEXT("Time"), FString::Printf(TEXT("%.0fs"), Meter.Lasted) }, { TEXT("Best hit"), FAshenMeter::Count(Meter.Best) } };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Lines); ++Index)
		{
			const float LX = X + (Index % 2 ? Wide / 2.f + 4.f * K : 10.f * K), LY = Y + (36.f + 16.f * (Index / 2)) * K;
			Text(Lines[Index].Key, LX, LY, 8.f, Hex(TEXT("B5AA92")), 0.f);
			Text(Lines[Index].Value, LX + Wide / 2.f - 16.f * K, LY, 8.f, FLinearColor::White, 1.f);
		}
		for (int32 Index = 0; Index < Rows; ++Index)
		{
			const FAshenMeter::FSource& Each = Meter.Sources[Index];
			const float LY = Y + (87.f + Index * 21.f) * K;
			Text(Each.Name, X + 10.f * K, LY, 8.f, Plain, 0.f);
			Text(FString::Printf(TEXT("%.0f%%"), Each.Total / Meter.Total * 100.f), X + Wide - 10.f * K, LY, 8.f, Plain, 1.f);
			Box(X + 10.f * K, LY + 14.f * K, Wide - 20.f * K, 3.f * K, Hex(TEXT("000000"), 0.5f), 1.5f * K);
			Box(X + 10.f * K, LY + 14.f * K, (Wide - 20.f * K) * FMath::Clamp(Each.Total / Meter.Sources[0].Total, 0.03f, 1.f), 3.f * K, Each.Hue * 0.8f + FLinearColor(0.f, 0.f, 0.f, 0.2f), 1.5f * K);
		}
	}
	// Names: the same size near and far, and each steps up out of the way of a nearer one.
	{
		TArray<FSlateRect> Taken;
		for (const FAshenHudState::FPlate& Each : State.Plates)
		{
			const float Size = 8.f + 2.5f * Each.Near, Wide = Each.Text.Len() * Size * 0.62f * K, Tall = Size * 1.75f * K;
			float X = Each.At.X * Screen.X, Y = Each.At.Y * Screen.Y - Tall;
			for (int32 Try = 0; Try < 8; ++Try)
			{
				const FSlateRect Is(X - Wide / 2.f, Y, X + Wide / 2.f, Y + Tall);
				if (!Taken.ContainsByPredicate([&Is](const FSlateRect& Other) { return FSlateRect::DoRectanglesIntersect(Is, Other); }))
				{
					break;
				}
				Y -= Tall * 1.02f;
			}
			Taken.Add(FSlateRect(X - Wide / 2.f, Y, X + Wide / 2.f, Y + Tall));
			if (Y > 40.f * K)
			{
				Text(Each.Text, X, Y, Size, Each.Hue.CopyWithNewOpacity(0.35f + 0.65f * Each.Near));
				const float Long = 118.f * K;
				float Under = Y + Tall;
				if (Each.Threat >= 0.f && Each.Near > 0.25f)
				{
					// Threat: red on the hero, gold by a taunt, blue on a companion, with how near the hero is to the head of its list.
					const FLinearColor Hue = Hex(Each.Mark == 2 ? TEXT("FFB347") : Each.Mark == 1 ? TEXT("FF5A42") : TEXT("6AB8FF"));
					const float Share = Each.Mark == 3 ? FMath::Clamp(Each.Threat, 0.f, 1.f) : 1.f, High = 4.f * K;
					Box(X - Long / 2.f, Under, Long, High, Hex(TEXT("0C0A08"), 0.9f), 2.f * K, Hue * 0.45f + FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.8f * K);
					Box(X - Long / 2.f + 0.8f * K, Under + 0.8f * K, FMath::Max((Long - 1.6f * K) * Share, 1.f), High - 1.6f * K, Hue, 1.4f * K);
					Text(Each.Mark == 2 ? FString(TEXT("Taunted")) : Each.Mark == 1 ? FString(TEXT("After you")) : FString::Printf(TEXT("After %s   %.0f%%"), *Each.MarkName, FMath::Min(Each.Threat, 1.f) * 100.f), X, Under + High, 7.5f, Hue);
					Under += High + 13.f * K;
				}
				if (Each.Chant >= 0.f)
				{
					Box(X - Long / 2.f, Under, Long, 11.f * K, Hex(TEXT("120C08"), 0.92f), 4.f * K, Hex(TEXT("FFB347")), 1.2f * K);
					Box(X - Long / 2.f + 1.5f * K, Under + 1.5f * K, FMath::Max((Long - 3.f * K) * FMath::Clamp(Each.Chant, 0.f, 1.f), 1.f), 8.f * K, Hex(TEXT("E07A1A")), 3.f * K);
					Text(Each.Spell, X, Under - 1.f * K, 7.f, FLinearColor::White);
				}
				else if (Each.Stagger >= 0.f)
				{
					Box(X - Long / 2.f, Under, Long, 5.f * K, Hex(TEXT("0C1016"), 0.92f), 2.f * K, Hex(TEXT("7FA8D8")), 1.f * K);
					Box(X - Long / 2.f + 1.f * K, Under + 1.f * K, FMath::Max((Long - 2.f * K) * FMath::Clamp(Each.Stagger, 0.f, 1.f), 1.f), 3.f * K, Hex(TEXT("BFE0FF")), 1.5f * K);
				}
			}
		}
	}
	// Numbers that rise off a blow, spread, and fade.
	for (const FAshenHudState::FNumber& Each : State.Numbers)
	{
		const float T = Each.Age / 1.1f, Up = 1.f - FMath::Square(1.f - T), Fade = FMath::Clamp((1.f - T) / 0.4f, 0.f, 1.f), Pop = 1.f + 0.55f * FMath::Square(FMath::Clamp(1.f - Each.Age / 0.16f, 0.f, 1.f));
		Text(Each.Text, Each.At.X * Screen.X + Each.Aside * 46.f * K * Up, Each.At.Y * Screen.Y - 62.f * K * Up, Each.Size * Pop, Each.Hue.CopyWithNewOpacity(Fade));
	}
	// The whole of the place, on M.
	if (Ui.bBigMap && Chart)
	{
		const float Tall = Screen.Y * 0.8f, Wide = FMath::Min(Screen.X * 0.62f, Tall * 1.25f), X = (Screen.X - Wide) / 2.f, Y = Screen.Y * 0.07f;
		Frame(X, Y, Wide, Tall, Hex(TEXT("0D0A07"), Ui.bSolid ? 1.f : 0.9f), Trim, 10.f * K);
		Text(State.MapName, Screen.X / 2.f, Y + 10.f * K, 15.f, Gold);
		if (!State.MapNote.IsEmpty())
		{
			Text(State.MapNote, Screen.X / 2.f, Y + 36.f * K, 9.f, Hex(TEXT("D8C9A8")));
		}
		const float Top = Y + 56.f * K, High = Tall - 96.f * K, Across = Wide - 28.f * K;
		const FBox2D Shown = Chart->Known.bIsValid ? Chart->Known : Chart->Bounds;
		const FVector2D Half = Shown.GetExtent();
		// As near as lets all that is known be seen.
		const float Per = FMath::Min(High * 0.5f / FMath::Max(Half.X + 250.0, 1400.0), Across * 0.5f / FMath::Max(Half.Y + 250.0, 1400.0)) * (Chart->bPhoto ? 1.f : 1.f);
		Survey(X + 14.f * K, Top, Across, High, Shown.GetCenter(), FMath::Min(Across, High) * 0.5f / Per, false, true);
		struct FKey_ { const TCHAR* Hue; const TCHAR* Name; };
		static const FKey_ Below[] = { { TEXT("FFFFFF"), TEXT("You") }, { TEXT("FF4A32"), TEXT("Foes") }, { TEXT("FFC24A"), TEXT("The gate") }, { TEXT("9AD0FF"), TEXT("Way in") }, { TEXT("7CDE8A"), TEXT("To gather") } };
		static const FKey_ Above[] = { { TEXT("FFFFFF"), TEXT("You") }, { TEXT("FFE2A0"), TEXT("Shops") }, { TEXT("FFC24A"), TEXT("Portal") }, { TEXT("FF3A5A"), TEXT("War Table") }, { TEXT("C8A8FF"), TEXT("Services") } };
		const FKey_* Legend = State.bInTown ? Above : Below;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const float LX = Screen.X / 2.f + (Index - 2.5f) * 108.f * K, LY = Y + Tall - 28.f * K;
			Box(LX, LY + 3.f * K, 9.f * K, 9.f * K, Hex(Legend[Index].Hue), 4.5f * K, Hex(TEXT("120C06")), 1.f * K);
			Text(Legend[Index].Name, LX + 15.f * K, LY, 9.f, Plain, 0.f);
		}
		Text(AshenUi::KeyName(AshenUi::KeyFor(TEXT("map"))) + TEXT(" closes"), X + Wide - 14.f * K, Y + 12.f * K, 9.f, Hex(TEXT("BFB49C")), 1.f);
	}
	// Long words are broken over two lines, so that they keep between the globes.
	FString Over, Under = State.Toast;
	if (Under.Len() > 88)
	{
		const int32 Break = Under.Find(TEXT(" "), ESearchCase::CaseSensitive, ESearchDir::FromStart, Under.Len() / 2);
		if (Break != INDEX_NONE)
		{
			Over = Under.Left(Break);
			Under.RightChopInline(Break + 1);
		}
	}
	const float ToastSize = Under.Len() > 88 ? 9.5f : 12.f;
	Text(Over, Screen.X / 2.f, BarY - 96.f * K, ToastSize, Hex(TEXT("96C8FF")));
	Text(Under, Screen.X / 2.f, BarY - 76.f * K, ToastSize, Hex(TEXT("96C8FF")));
	// What was just come by, down the left: its picture, how many, and its name.
	float LineY = Screen.Y * 0.40f;
	for (const UAshenGame::FGot& Each : State.Got)
	{
		const float Age = float(FPlatformTime::Seconds() - Each.When), Seen = FMath::Clamp((6.f - Age) / 1.2f, 0.f, 1.f), In = 1.f - FMath::Square(1.f - FMath::Clamp(Age / 0.22f, 0.f, 1.f));
		static TMap<FString, TSharedPtr<FSlateBrush>> Drawn;
		TSharedPtr<FSlateBrush>& Brush = Drawn.FindOrAdd(Each.Icon);
		if (!Brush.IsValid())
		{
			Brush = MakeShared<FSlateBrush>();
			Brush->ImageSize = FVector2D(64.0, 64.0);
			Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
			const FString File = FPaths::GetBaseFilename(Each.Icon);
			if (UTexture2D* Texture = Each.Icon.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/UI/%s.%s"), *Each.Icon, *File), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Texture->AddToRoot();
				Brush->SetResourceObject(Texture);
				Brush->DrawAs = ESlateBrushDrawType::Image;
			}
		}
		const float X = 18.f * K - 60.f * K * (1.f - In), Side = 32.f * K;
		Box(X, LineY, 236.f * K, 38.f * K, Panel.CopyWithNewOpacity(0.78f * Seen), 7.f * K, Each.Colour.CopyWithNewOpacity(0.55f * Seen), 1.2f * K);
		FSlateDrawElement::MakeBox(Out, ++Layer, Place(X + 5.f * K, LineY + 3.f * K, Side, Side), Brush.Get(), ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Seen));
		Text(Each.Text.Len() > 25 ? Each.Text.Left(24) + TEXT(".") : Each.Text, X + 44.f * K, LineY + 10.f * K, 10.f, Each.Colour.CopyWithNewOpacity(Seen), 0.f);
		Text(Each.Count > 1 ? FString::Printf(TEXT("x%d"), Each.Count) : FString(), X + 228.f * K, LineY + 10.f * K, 10.f, Plain.CopyWithNewOpacity(Seen), 1.f);
		LineY += 42.f * K;
	}
	return Layer;
}

// ---- the corner: the Folio and the settings

void SAshenCorner::Construct(const FArguments& Args)
{
	OnFolio = Args._OnFolio;
	OnSettings = Args._OnSettings;
	auto One = [](int32 Which, const TCHAR* Key, const TCHAR* Name, FSimpleDelegate Does)
	{
		return SNew(SAshenEmblem).Which(Which).Key(Key).Name(Name).OnPress(Does);
	};
	ChildSlot.HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 16.f, 12.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[One(0, TEXT("gear"), TEXT("Folio"), OnFolio)]
		+ SHorizontalBox::Slot().AutoWidth()[One(1, TEXT("options"), TEXT("Settings"), OnSettings)]
	];
}

void SAshenEmblem::Construct(const FArguments& Args)
{
	Which = Args._Which;
	Key = Args._Key;
	Name = Args._Name;
	OnPress = Args._OnPress;
	SetCursor(EMouseCursor::Hand);
}

FReply SAshenEmblem::OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	OnPress.ExecuteIfBound();
	return FReply::Handled();
}

int32 SAshenEmblem::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2f Size(Geometry.GetLocalSize());
	const float K = Size.X / 64.f;
	const bool bLit = IsHovered();
	auto Box = [&](float X, float Y, float W, float H, const FLinearColor& Fill, float Radius = 0.f, const FLinearColor& Edge = FLinearColor::Transparent, float Border = 0.f)
	{
		const FSlateRoundedBoxBrush Brush(FLinearColor::White, Radius * K, Edge, Border * K);
		FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(FVector2f(W, H) * K, FSlateLayoutTransform(FVector2f(X, Y) * K)), &Brush, ESlateDrawEffect::None, Fill);
	};
	const FLinearColor Gilt = Hex(bLit ? TEXT("FFE2A0") : TEXT("C9A45C")), Dark = Hex(TEXT("120C07"), 0.94f), Deep = Hex(TEXT("3A2512"));
	Box(-1.f, -1.f, 66.f, 66.f, FLinearColor(0.f, 0.f, 0.f, 0.5f), 13.f);
	Box(0.f, 0.f, 64.f, 64.f, Dark, 12.f, Gilt, 2.f);
	Box(4.f, 4.f, 56.f, 56.f, FLinearColor::Transparent, 9.f, Gilt.CopyWithNewOpacity(0.35f), 1.f);
	if (Which == 0)
	{
		// A book bound in red leather, with gilt corners, a clasp and a flame on its cover.
		Box(17.f, 8.f, 32.f, 34.f, Hex(TEXT("E8D9B4")), 3.f, Hex(TEXT("8A744A")), 1.f);
		Box(14.f, 6.f, 32.f, 34.f, Hex(bLit ? TEXT("9A3222") : TEXT("742418")), 3.f, Hex(TEXT("2A0C06")), 1.4f);
		Box(14.f, 6.f, 6.f, 34.f, Hex(TEXT("4A150C")), 2.f);
		for (const float Y : { 12.f, 21.f, 30.f })
		{
			Box(14.f, Y, 6.f, 1.8f, Gilt);
		}
		Box(24.f, 10.f, 18.f, 26.f, FLinearColor::Transparent, 2.f, Gilt, 1.3f);
		Box(29.5f, 16.f, 7.f, 13.f, Hex(TEXT("FF9A3A")), 3.5f);
		Box(31.2f, 21.f, 3.6f, 7.f, Hex(TEXT("FFE9A8")), 1.8f);
		Box(43.f, 20.f, 7.f, 6.f, Gilt, 1.5f, Hex(TEXT("5A431C")), 1.f);
	}
	else
	{
		// A cog wheel, cut tooth by tooth.
		const FSlateRenderTransform& Transform = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
		const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
		const float Turn = bLit ? FMath::Fmod(static_cast<float>(FPlatformTime::Seconds()) * 0.6f, UE_TWO_PI) : 0.f;
		const FVector2f Mid(32.f, 25.f);
		auto Wheel = [&](float Grow, const FColor& Hue)
		{
			TArray<FSlateVertex> Points;
			TArray<SlateIndex> Faces;
			constexpr int32 Parts = 32;
			for (int32 Index = 0; Index <= Parts; ++Index)
			{
				const float Angle = Turn + Index * UE_TWO_PI / Parts, R = (Index % 4 < 2 ? 18.f : 13.6f) + Grow;
				const FVector2f Way(FMath::Cos(Angle), FMath::Sin(Angle));
				Points.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, (Mid + Way * FMath::Max(6.2f - Grow, 1.f)) * K, FVector2f::ZeroVector, Hue));
				Points.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, (Mid + Way * R) * K, FVector2f::ZeroVector, Hue));
				if (Index > 0)
				{
					const SlateIndex At = Index * 2;
					Faces.Append({ static_cast<SlateIndex>(At - 2), static_cast<SlateIndex>(At - 1), At, At, static_cast<SlateIndex>(At - 1), static_cast<SlateIndex>(At + 1) });
				}
			}
			FSlateDrawElement::MakeCustomVerts(Out, ++Layer, White, Points, Faces, nullptr, 0, 0);
		};
		Wheel(1.6f, FColor(22, 12, 5));
		Wheel(0.f, Gilt.ToFColor(true));
		Wheel(-3.6f, Hex(bLit ? TEXT("B98A3E") : TEXT("8E6A30")).ToFColor(true));
	}
	auto Say = [&](const FString& What, float X, float Y, int32 Points, const FLinearColor& Hue, bool bRight)
	{
		FSlateFontInfo Font = AshenStyle::Font(true, FMath::RoundToInt(Points * K));
		Font.OutlineSettings = FFontOutlineSettings(1, FLinearColor(0.f, 0.f, 0.f, 0.95f));
		const FVector2f Extent(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(What, Font));
		FSlateDrawElement::MakeText(Out, ++Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2f(bRight ? X * K - Extent.X : X * K - Extent.X * 0.5f, Y * K))), What, Font, ESlateDrawEffect::None, Hue);
	};
	Say(Name, 32.f, 42.f, 9, Hex(TEXT("F4E4C0")), false);
	Say(AshenUi::KeyName(AshenUi::KeyFor(*Key)).Left(4), 59.f, 3.f, 10, Gilt, true);
	return Layer;
}
