#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class UTexture;
class UTexture2D;

/** A map of the place the hero is in: one picture of all of it, and what is marked on it. Up is the world's X, right its Y. */
struct FAshenChart
{
	enum class EMark : uint8 { Foe, Boss, Gate, Start, Gather, Shop, Spot, Safe, Chest };
	struct FMark
	{
		FVector2D At;
		EMark What;
		FString Name;
	};
	enum class ECell : uint8 { Solid, Ground, Pit, Pillar, Step };

	/** Of cells: columns run along the world's Y from the corner, rows along its X. */
	void Lay(int32 InWide, int32 InHigh, double InCell, const FVector2D& InCorner, const FLinearColor& Earth, const FLinearColor& Pool);
	/** From straight above, once, with a camera of its own. Reach is half as wide as what it takes in. */
	void Photograph(AActor* Owner, const FVector& Middle, float Reach);
	/** Paints what has come to light since the last time. */
	void Refresh();
	void Reveal(int32 Index);

	TArray<ECell> Cells;
	/** How high each cell lies, in centimetres. */
	TArray<float> Lift;
	TArray<bool> Seen;
	TArray<FMark> Marks;
	/** What the picture covers, X up and Y right, and the part of it that has been seen. */
	FBox2D Bounds = FBox2D(ForceInit), Known = FBox2D(ForceInit);
	TStrongObjectPtr<UTexture> Picture;
	bool bPhoto = false;

private:
	static constexpr int32 Dots = 12;
	FColor Dot(double Column, double Row) const;
	int32 Wide = 0, High = 0;
	double Cell = 100.0;
	FLinearColor Ground, Deep;
	float Top = 0.f, Low = 0.f;
	TArray<FColor> Paint;
	TArray<int32> Fresh;
};
