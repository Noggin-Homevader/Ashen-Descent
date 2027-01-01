#pragma once

#include "CoreMinimal.h"
#include "AshenStroll.h"
#include "Components/ActorComponent.h"
#include "AshenMonsterBody.generated.h"

class UPoseableMeshComponent;

/**
 * A painted monster on its own skeleton, moving the way the web game moves it. The movement is the web game's own,
 * recorded pose by pose into Resources/Rigs: standing, walking, striking and dying.
 */
UCLASS()
class ASHENDUNGEON_API UAshenMonsterBody : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Where one of the townsfolk is looking, in degrees to the left and up. */
	FVector2D Gaze = FVector2D::ZeroVector;
	/** The room its body takes up, standing, in the space of what it is fixed to. */
	FBox Frame() const;
	UAshenMonsterBody();

	/** Puts the model on the actor. Null if it has no rigged mesh or no recorded movement. */
	USceneComponent* Wear(USceneComponent* Parent, const TCHAR* Model, float Feet, float Scale);

	/** The same for a person: a whole outfit on one skeleton, moving as the game's own heroes do. */
	bool WearFolk(USceneComponent* Parent, const TArray<FString>& Outfit, const struct FAshenPalette& Palette, float Scale, float Broad = 1.f, int32 Trait = 0);

	/** Puts a weapon in its hand, and a shield on the other arm. */
	void Arm(const FString& Weapon, bool bLeft, bool bUpright, bool bShield);
	/** Puts another body on the same bones: one carved piece to each, named after it. */
	void Husk(const TCHAR* Kind, const FLinearColor& Light);
	/** The Abomination as he has been sewn together: one piece to a place, his own where nothing else is. */
	void Patchwork(const TMap<FName, FName>& Sewn);
	/** An empty suit of armour that holds itself together by its own light. */
	void Suit(const FLinearColor& Light);
	/** Steeps it in a colour, for what is no beast of flesh. */
	void Steep(const FLinearColor& Dye);
	/** Hangs a piece on a bone as it lies in the model's own space. */
	class UStaticMeshComponent* Hang(const TCHAR* Craft, FName Bone, const FLinearColor& Light);
	/** Hangs on it everything that was carved for its kind: horns, plates, claws, trophies. */
	void Deck(int32 Standing = 2);
	/** Beasts rake, men cut, great ones pound: what is seen in the air as the blow goes through. */
	void Trail() const;
	/** Blows leave a trail. Those of townsfolk and the idle do not. */
	bool bTrails = false;
	/** True once in each blow, at the moment it goes through. */
	bool Through();

	/** Degrees it is rolled about its own length, as a crocodile rolls. */
	float Spin = 0.f;

	/** Plays a blow; townsfolk gesture instead. */
	void Strike();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	struct FRig;

private:
	UPROPERTY(Transient) TObjectPtr<UPoseableMeshComponent> Mesh;
	/** The rest of an outfit, posed with the first piece. */
	UPROPERTY(Transient) TArray<TObjectPtr<UPoseableMeshComponent>> Others;
	/** Hair with no bones of its own. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Loose;
	/** What is held, by the bone that holds it, and how it lies there when the body stands as in its file. */
	bool bCut = false, bPassed = false;
	struct FHeld { TWeakObjectPtr<class UStaticMeshComponent> Piece; FName Bone; FTransform At; FVector Fist = FVector::ZeroVector; bool bShield = false; };
	TArray<FHeld> Held;
	bool bFolk = false;
	AshenStroll::FAct Act;
	float Tempo = 1.f, Height = 1.f;
	/** Its blows are made here, where none was recorded: with what it holds, or its fists. */
	bool bOwnBlows = false;
	/** Rears up on its hind feet. */
	bool bRears = false;
	/** How strongly the recorded blow is played: some were only a twitch. */
	float Gain = 1.f;
	/** What it holds, by the first letters of the file. */
	FString HeldKind;
	/** Which of its blows this one is. */
	int32 Style = 0;
	int32 Blows = 0;
	/** Seconds this one takes. */
	float Takes = 0.55f;
	/** The goblin that grows from a war-horse's shoulders, and for that goblin, the horse. */
	UPROPERTY(Transient) TObjectPtr<UAshenMonsterBody> Rider;
	bool bRides = false;
	float RideLift = 0.f;
	/** Swings the arms and what they hold through a blow. Placed is every bone in mesh space. */
	void Swing(float Even, float Strong, TArray<FTransform>& Placed, TMap<const FHeld*, FTransform>& Turned);
	/** A person's own hands, left then right, and how the head's pieces sit on it. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Palms;
	bool bFullHair = true;
	/** Reads the resting places of the recording's bones on a mesh. */
	void ReadRest(const class USkeletalMesh* Asset);
	class UPoseableMeshComponent* AddMesh(USceneComponent* Parent, class USkeletalMesh* Asset);

	TSharedPtr<const FRig> Rig;
	/** For each bone of the recording: the mesh bone's reference pose in mesh space, if the mesh has it. */
	TArray<TPair<FName, FTransform>> Rest;

	FVector Stand = FVector::ZeroVector;
	float Time = 0.f;
	float Phase = 0.f;
	float Moving = 0.f;
	/** Seconds into a blow, or below zero between blows. */
	float Blow = -1.f;
	float DeadFor = 0.f;
	/** Weight thrown into a blow, and the same eased; and how far a hit has rocked it. */
	float Thrown = 0.f, Leaned = 0.f, Rocked = 0.f;
	float Hurt = 0.f;
	double LastHP = 0.0;
	bool bWasSwinging = false;
	/** The upright ones, and those that fly, are laid down here: the web game only sinks them into the ground. */
	bool bTopples = false;
	/** Which model it wears. */
	FString Kind_;
	/** On four legs they roll onto a side; on two they go over backwards. */
	bool bRolls = false;
	/** How far the pivot is raised in life, to be given back as it falls. */
	/** Hangs on a tail instead of standing on legs. */
	bool bTail = false;
	float Hover = 0.f;
	/** Degrees it pitches in falling, and how high off the floor its pivot then lies. */
	float FallPitch = 86.f;
	float Lie = 16.f;
};
