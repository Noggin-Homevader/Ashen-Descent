#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

/** The tree the skills grow on: a root with the hero's emblem, three boughs, and a branch to every skill. What is learnt is in leaf and alight. */
class SAshenTree : public SLeafWidget
{
public:
	struct FNode
	{
		/** Where it is, where it hangs from, and the tier it is of. */
		FVector2f At, From;
		FLinearColor Hue = FLinearColor::White;
		/** How much of its ranks it has, from 0 to 1. */
		float Share = 0.f;
		bool bLearnt = false, bCan = false, bPicked = false, bRoot = false;
	};
	static constexpr float Wide = 540.f, High = 420.f, Radius = 29.f;

	SLATE_BEGIN_ARGS(SAshenTree) {}
		SLATE_ARGUMENT(TArray<FNode>, Nodes)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Nodes = Args._Nodes;
		ForceVolatile(true);
		SetVisibility(EVisibility::HitTestInvisible);
	}

	static FVector2f Root() { return FVector2f(Wide * 0.5f, 399.f); }
	/** Each bough has two columns; they bow outward and down a little as a tree's do. */
	static FVector2f Place(int32 Column, int32 Tier, int32 Tiers)
	{
		const float X = 46.f + 89.6f * Column, Off = (X - Wide * 0.5f) / (Wide * 0.5f);
		return FVector2f(X, 311.f - Tier * (Tiers > 3 ? 81.f : 104.f) + 16.f * Off * Off);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Wide, High); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
	{
		const double Now = FPlatformTime::Seconds();
		const FPaintGeometry Whole = Geometry.ToPaintGeometry();
		auto Line = [&](const TArray<FVector2f>& Points, const FLinearColor& Hue, float Thick, int32 Over = 0)
		{
			FSlateDrawElement::MakeLines(Out, Layer + Over, Whole, Points, ESlateDrawEffect::None, Hue, true, Thick);
		};
		auto Curve = [](const FVector2f& A, const FVector2f& B, float Lean)
		{
			// Leaves upward and arrives upward, as growing things do.
			TArray<FVector2f> Points;
			const float Reach = FMath::Max(FMath::Abs(B.Y - A.Y) * 0.55f, 24.f);
			const FVector2f C = A + FVector2f(Lean, -Reach), D = B + FVector2f(-Lean * 0.4f, Reach);
			for (int32 Step = 0; Step <= 18; ++Step)
			{
				const float U = Step / 18.f, V = 1.f - U;
				Points.Add(A * (V * V * V) + C * (3.f * V * V * U) + D * (3.f * V * U * U) + B * (U * U * U));
			}
			return Points;
		};
		auto Ring = [&](const FVector2f& At, float R, float From, float Part, const FLinearColor& Hue, float Thick, int32 Over)
		{
			TArray<FVector2f> Points;
			const int32 Steps = FMath::Max(3, FMath::CeilToInt(44 * Part));
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const float Angle = UE_TWO_PI * (From + Part * Step / Steps) - UE_HALF_PI;
				Points.Add(At + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * R);
			}
			Line(Points, Hue, Thick, Over);
		};
		auto Disc = [&](const FVector2f& At, float R, const FLinearColor& Hue, int32 Over)
		{
			static const FSlateRoundedBoxBrush Round = []
			{
				FSlateRoundedBoxBrush Made(FLinearColor::White, 1.f);
				Made.OutlineSettings = FSlateBrushOutlineSettings();
				Made.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
				return Made;
			}();
			FSlateDrawElement::MakeBox(Out, Layer + Over, Geometry.ToPaintGeometry(FVector2f(R * 2.f, R * 2.f), FSlateLayoutTransform(At - FVector2f(R, R))), &Round, ESlateDrawEffect::None, Hue);
		};

		// Rings of the years, faint, about the root.
		for (int32 Year = 1; Year <= 7; ++Year)
		{
			Ring(Root(), 56.f * Year, -0.25f, 0.5f, FLinearColor(0.85f, 0.62f, 0.3f, 0.055f), 1.2f, 0);
		}
		const FLinearColor Shade(0.012f, 0.007f, 0.004f, 0.9f), Bark(0.10f, 0.055f, 0.026f), Light(0.24f, 0.145f, 0.07f);
		// The roots, and then every branch: its shadow, its bark and the light along it.
		for (const float Side : { -1.f, -0.45f, 0.4f, 1.f })
		{
			const TArray<FVector2f> Way = Curve(Root() + FVector2f(Side * 96.f, 31.f), Root() + FVector2f(Side * 10.f, 2.f), -Side * 46.f);
			Line(Way, Shade, 9.f);
			Line(Way, Bark, 6.f, 1);
			Line(Way, Light, 1.6f, 2);
		}
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			for (const FNode& Each : Nodes)
			{
				const float Lean = (Each.At.X - Each.From.X) * 0.15f, Thick = Each.bRoot ? 10.f : 7.f;
				Line(Curve(Each.From, Each.At, Lean), Pass == 0 ? Shade : Pass == 1 ? Bark : Light, Pass == 0 ? Thick + 3.f : Pass == 1 ? Thick : 1.8f, Pass);
			}
		}
		for (int32 Index = 0; Index < Nodes.Num(); ++Index)
		{
			const FNode& Each = Nodes[Index];
			const float Lean = (Each.At.X - Each.From.X) * 0.15f, Breath = 0.5f + 0.5f * FMath::Sin(Now * 1.7 + Index);
			if (Each.bLearnt)
			{
				const TArray<FVector2f> Way = Curve(Each.From, Each.At, Lean);
				Line(Way, Each.Hue.CopyWithNewOpacity(0.16f + 0.06f * Breath), 11.f, 3);
				Line(Way, Each.Hue.CopyWithNewOpacity(0.85f), 2.4f, 4);
				// A little of it goes up the branch now and then.
				const float Along = FMath::Frac(Now * 0.22 + Index * 0.37) * (Way.Num() - 1);
				const int32 Step = FMath::Min(FMath::FloorToInt(Along), Way.Num() - 2);
				const FVector2f Mote = FMath::Lerp(Way[Step], Way[Step + 1], Along - Step);
				Disc(Mote, 4.5f, Each.Hue.CopyWithNewOpacity(0.28f), 5);
				Disc(Mote, 2.f, FLinearColor(1.f, 0.98f, 0.9f, 0.95f), 6);
				// In leaf.
				for (const float U : { 0.35f, 0.62f })
				{
					const int32 From = FMath::RoundToInt(U * (Way.Num() - 1));
					const FVector2f Run = (Way[FMath::Min(From + 1, Way.Num() - 1)] - Way[From - 1]).GetSafeNormal();
					for (const float Side : { -1.f, 1.f })
					{
						const FVector2f Off(Run.Y * Side, -Run.X * Side), Tip = Way[From] + Off * 9.f + Run * 7.f;
						Line({ Way[From], Way[From] + Off * 6.5f + Run * 1.5f, Tip, Way[From] + Off * 3.f + Run * 6.5f, Way[From] }, Each.Hue.CopyWithNewOpacity(0.5f), 1.4f, 4);
					}
				}
			}
			// The medallion it hangs on: dark glass in a rim, with its ranks told round the edge.
			Disc(Each.At + FVector2f(0.f, 2.f), Radius + 4.f, FLinearColor(0.f, 0.f, 0.f, 0.55f), 7);
			if (Each.bPicked || (Each.bCan && !Each.bLearnt))
			{
				const FLinearColor Halo = Each.bPicked ? FLinearColor(1.f, 0.68f, 0.24f) : FLinearColor(0.3f, 0.95f, 0.4f);
				Disc(Each.At, Radius + 8.f, Halo.CopyWithNewOpacity(Each.bPicked ? 0.34f : 0.10f + 0.16f * Breath), 8);
			}
			Disc(Each.At, Radius + 2.f, Each.bLearnt ? FLinearColor(0.34f, 0.2f, 0.075f) : FLinearColor(0.075f, 0.05f, 0.032f), 9);
			Disc(Each.At, Radius - 1.5f, FLinearColor(0.012f, 0.009f, 0.008f), 10);
			if (Each.bLearnt)
			{
				Disc(Each.At, Radius - 1.5f, Each.Hue.CopyWithNewOpacity(0.13f), 11);
				Ring(Each.At, Radius + 0.5f, 0.f, FMath::Max(Each.Share, 0.03f), Each.Hue, 3.2f, 12);
			}
		}
		// The heart of it.
		const float Beat = 0.5f + 0.5f * FMath::Sin(Now * 1.2);
		Disc(Root(), 42.f, FLinearColor(1.f, 0.5f, 0.14f, 0.07f + 0.05f * Beat), 8);
		Disc(Root(), 31.f, FLinearColor(0.34f, 0.2f, 0.075f), 9);
		Disc(Root(), 28.f, FLinearColor(0.012f, 0.009f, 0.008f), 10);
		return Layer + 13;
	}

private:
	TArray<FNode> Nodes;
};
