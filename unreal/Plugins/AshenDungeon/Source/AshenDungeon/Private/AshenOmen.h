#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenOmen.generated.h"

class UAshenField;

/** Ground marked before something lands on it: one shape that fills as the moment comes, and go when it has. */
UCLASS()
class AAshenOmen : public AActor
{
	GENERATED_BODY()

public:
	AAshenOmen();

	struct FSpot { FVector At; float Radius; };
	static AAshenOmen* Raise(UWorld* World, const TArray<FSpot>& Spots, float Seconds, const FLinearColor& Colour);
	static TArray<FSpot> Lane(const FVector& From, const FVector& Way, float Long, float Half);
	static TArray<FSpot> Cone(const FVector& From, const FVector& Way, float Long, float HalfAngle);

	/** Whether somebody stands on any of it. */
	bool Holds(const FVector& Where) const;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UAshenField> Field;
	TArray<FSpot> Marked;
	float Age = 0.f, Lasts = 1.f;
};
