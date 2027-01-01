#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenStage.generated.h"

/** The candlelit dais a hero stands on while they are made, away from the town. */
UCLASS()
class ASHENDUNGEON_API AAshenStage : public AActor
{
	GENERATED_BODY()

public:
	AAshenStage();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Where the hero's feet go. */
	FVector Mark() const { return GetActorLocation() + FVector(0.f, 0.f, 24.f); }
	/** Close to the face, or the whole figure; Aside moves the figure to the free part of the screen. */
	void Look(bool bNear, float Aside);

private:
	void Piece(const TCHAR* Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, bool bSolid = false, bool bGlows = false);

	UPROPERTY() TObjectPtr<class UCameraComponent> Eye;
	UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Candles;
	FVector Wanted = FVector(430.f, 0.f, 120.f);
	FRotator Facing = FRotator(-3.f, 180.f, 0.f);
	bool bSettled = false;
};
