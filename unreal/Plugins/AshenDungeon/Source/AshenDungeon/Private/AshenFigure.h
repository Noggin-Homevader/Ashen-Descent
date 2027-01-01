#pragma once

#include "CoreMinimal.h"
#include "AshenMirror.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

/** The window in the book the hero is seen through: drag to turn them, wheel to come nearer. */
class SAshenFigure : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenFigure) {}
		SLATE_ARGUMENT(AAshenMirror*, Mirror)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Mirror = Args._Mirror;
		SetCursor(EMouseCursor::GrabHand);
	}

	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override
	{
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override
	{
		return FReply::Handled().ReleaseMouseCapture();
	}
	virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
	{
		if (HasMouseCapture() && Mirror.IsValid())
		{
			Mirror->Turn(Event.GetCursorDelta().X * -0.6f);
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& Event) override
	{
		if (Mirror.IsValid())
		{
			Mirror->Near(Event.GetWheelDelta() * 0.17f);
		}
		return FReply::Handled();
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(120.0, 200.0); }
	virtual bool ComputeVolatility() const override { return true; }

	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		if (Mirror.IsValid() && Mirror->Picture)
		{
			Brush.SetResourceObject(Mirror->Picture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			// The middle of the picture, whatever the window's shape.
			const FVector2D Size = Geometry.GetLocalSize();
			const double Shape = Size.X / FMath::Max(Size.Y, 1.0), Own = static_cast<double>(Mirror->Picture->SizeX) / Mirror->Picture->SizeY;
			const double Wide = FMath::Min(1.0, Shape / Own), High = FMath::Min(1.0, Own / Shape);
			Brush.SetUVRegion(FBox2f(FVector2f((1.0 - Wide) / 2.0, (1.0 - High) / 2.0), FVector2f((1.0 + Wide) / 2.0, (1.0 + High) / 2.0)));
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), &Brush, ESlateDrawEffect::IgnoreTextureAlpha, FLinearColor::White);
		}
		return Layer;
	}

private:
	TWeakObjectPtr<AAshenMirror> Mirror;
	mutable FSlateBrush Brush;
};
