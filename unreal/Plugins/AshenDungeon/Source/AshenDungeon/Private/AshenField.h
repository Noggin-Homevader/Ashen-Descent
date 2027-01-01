#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "AshenField.generated.h"

/** Marked ground of any shape, drawn as one: every disc laid on it runs into its neighbours, with a single edge about the lot. */
UCLASS()
class UAshenField : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UAshenField();
	/** Over a square of this width about a place on the floor. Dots is how finely it is kept. */
	void Begin(const FVector& InMiddle, float InSpan, int32 InDots, const FLinearColor& Colour, float Rim);
	void Wipe();
	/** Done is how near it is to going off, 0 to 1. */
	void Lay(const FVector& At, float Radius, float Done);
	/** Takes the other's ground out of this one's. */
	void Spare(const UAshenField& Other);
	void Show();
	void SetDone(float Done);
	bool IsBlank() const { return bBlank; }

private:
	UPROPERTY() TObjectPtr<class UTexture2D> Kept;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Paint;
	/** How far each dot is from the edge, below nothing within, and how near its ground is to going off. */
	TArray<float> Far, Near;
	FVector Middle = FVector::ZeroVector;
	float Span = 1.f, Reach = 100.f;
	int32 Dots = 0;
	bool bBlank = true, bShown = false;
};
