#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenShards.generated.h"

/** Solid pieces of an element that a skill throws up out of the ground: slabs, spires of ice, thorns, black glass. They stand a moment and sink. */
UCLASS(Transient)
class AAshenShards : public AActor
{
	GENERATED_BODY()

public:
	AAshenShards();

	/** One great cluster where something strikes, or a ring of them running outward. The skill's name sets how many, how far and how tall. */
	static void Play(UWorld* World, const FVector& At, FName Element, FName Skill, const FLinearColor& Light, float Reach, bool bRing, float Wait);

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece { TWeakObjectPtr<class UStaticMeshComponent> Mesh; FVector At; float Age, Holds, Scale, Yaw, Lean; };
	TArray<FPiece> Pieces;
	static int32 Standing;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
