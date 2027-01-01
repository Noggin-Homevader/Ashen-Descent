#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AshenBatBody.generated.h"

class UPoseableMeshComponent;

/** The web game's painted bat on its own skeleton, flying the way the web game flies it. */
UCLASS()
class ASHENDUNGEON_API UAshenBatBody : public UActorComponent
{
	GENERATED_BODY()

public:
	UAshenBatBody();

	/** Puts the bat on the actor. Null if its rigged model has not been imported. */
	USceneComponent* Wear(USceneComponent* Parent, float Feet, float Scale);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Mesh;

	/** Reference pose in mesh space, parents before children. */
	TArray<TPair<FName, FTransform>> Rest;

	float Time = 0.f;
	/** Sets each bat apart so a group does not flap in step. */
	float Seed = 0.f;
	float DeadFor = 0.f;
	float Hurt = 0.f;
	double LastHP = 0.0;
};
