#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AshenRaidBody.generated.h"

class UPoseableMeshComponent;

/** What a raid boss is doing with itself, each from 0 to 1. */
struct FAshenRaidPose
{
	float Time = 0.f;
	/** How briskly it walks, and how far along its stride it is, in radians. */
	float Move = 0.f;
	float Phase = 0.f;
	float Attack = 0.f;
	float Dead = 0.f;
	/** Rearing up. */
	float Up = 0.f;
	/** How deep it has gone under the sand. */
	float Dig = 0.f;
	float Snap = 0.f;
	float Open = 0.f;
	float Low = 0.f;
	/** The neck's swing, from -1 to 1. */
	float Turn = 0.f;
	float Flap = 0.f;
	/** Which limb the blow comes from: -1 the right, 1 the left, 0 both. And its manner: 0 down, 1 across, 2 a pounding with both, 3 a throw. */
	float Side = -1.f;
	int32 Style = 0;
	/** The way to the hero from where it faces, in radians, and how sharply it is turning: head and tail answer to these. */
	float Look = 0.f, Bend = 0.f;
	/** How far it leans into its going. */
	float Lean = 0.f;
	/** Off the ground, on the wing. */
	float Aloft = 0.f;
	/** How it leans into a turn in the air, whether its nose is up or down, how far it glides with still wings, and where in the beat they are. */
	float Bank = 0.f, Climb = 0.f, Glide = 0.f, Beat = 0.f;
	/** Its feet, in its own space: where they are planted, whatever the body does above them. */
	TArray<FVector> Foot;
	/** How far each is through a step: nothing while it stands. */
	TArray<float> Lift;
};

/**
 * The body of one of the four raid bosses, or of one of their young, on the bones Ashen Descent gives it.
 * The poses are worked out afresh every frame, as they are there, so that a cast can bend the whole creature.
 */
UCLASS()
class ASHENDUNGEON_API UAshenRaidBody : public UActorComponent
{
	GENERATED_BODY()

public:
	UAshenRaidBody();

	/** Kind: skarn, ash, vhool or hrim. A young one minds its own owner's movement; a boss is told its pose. */
	USceneComponent* Wear(USceneComponent* Parent, FName Kind, float Scale, float Feet, bool bYoung, int32 Face = 1);
	/** Whether this face of it has a body of its own, and needs no steeping in another colour. */
	bool HasOwnFace() const { return bOwnFace; }

	FAshenRaidPose Pose;
	/** Lays the pose on the bones. */
	void Apply();
	/** Plants the feet and takes a step with whichever is left behind. Those that came down are told of. */
	TArray<FVector> Walk(float DeltaTime);
	/** Lets the feet be put down afresh, after it has been moved bodily. */
	void Replant() { Steps.Reset(); }
	/** Its hide steeped in another colour, and a light of its own in the cracks. */
	void Steep(const FLinearColor& Dye);
	/** Where the end of a bone is now, in the world. */
	FVector Tip(FName Bone) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	struct FBone;
	struct FMove;

private:
	UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Mesh;
	FName Kind;
	bool bYoung = false, bOwnFace = false;
	float Age = 0.f;
	float Blow = -1.f;
	bool bWasSwinging = false;
	const TArray<FBone>* Bones = nullptr;
	struct FStep { FVector From, To; float Through = -1.f; };
	TArray<FStep> Steps;
	FVector LastAt = FVector::ZeroVector, Going = FVector::ZeroVector;
	/** Each bone as it stands in the file, in the mesh's space. */
	TArray<FTransform> Rest;
	TArray<FName> Names;
};
