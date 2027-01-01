#pragma once

#include "CoreMinimal.h"
#include "AshenMoves.h"
#include "Components/ActorComponent.h"
#include "AshenHeroBody.generated.h"

struct FAshenItem;
class UPoseableMeshComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Dresses the hero in the web game's own models. The mannequin stays underneath, unseen, and keeps playing
 * the animations; every frame its pose is copied onto the game's 14 bones.
 */
UCLASS()
class ASHENDUNGEON_API UAshenHeroBody : public UActorComponent
{
	GENERATED_BODY()

public:
	UAshenHeroBody();

	/** Loads the parts and hides the mannequin. False, leaving it shown, if the body is not imported. */
	bool Build();

	/** Puts on the game's own worn pieces for what the hero has equipped. */
	void Dress(const TArray<FAshenItem>& Worn, FName HeroClass = NAME_None, const struct FAshenPerson* Person = nullptr);
	/** How broad the hero is built: 1 is even. */
	float Breadth = 1.f;
	/** Nothing is worn over the hair. */
	bool bFullHair = true;
	/** The hands are plain-coloured: this is their own shade. */
	FLinearColor HandSkin = FLinearColor(0.7f, 0.42f, 0.29f);
	/** The pieces showing now, by file name. */
	const TArray<FString>& Wearing() const { return Outfit; }

	/** Where to hang something that belongs on a mannequin hand socket, or null when not dressed. */
	USceneComponent* Grip(FName Socket);

	/**
	 * Where something put away rides on the body: Hip (a sword's scabbard, left), HipBack (a dagger, right), Loop (an axe or
	 * mace through the belt, right), Front (a wand), Back (a long weapon), Shield and Quiver. Made when first asked for.
	 */
	USceneComponent* Carry(FName Place);

	/** Whether the game's body is on, and so posing its own arms. */
	/** A scabbard hangs at this place, this long: the belt reaches for it. */
	void Sheathed(FName Place, float Length);
	void Unsheathed() { Scabbards.Reset(); }
	/** The colours of the belt: those of the scabbard. */
	FLinearColor BeltHide = FLinearColor(0.10f, 0.045f, 0.02f), BeltMetal = FLinearColor(0.62f, 0.46f, 0.2f);

	bool IsDressed() const { return !Parts.IsEmpty(); }

	/** What the arms are to do this frame. Tilt is how far the held model is turned from the grip. */
	void Perform(EAshenHold Hold, EAshenMove Move, int32 Step, float Time, const FQuat& Tilt, int32 After = INDEX_NONE);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void PutOn(const TArray<FString>& Names);

	/** Colours what is worn. */
	void Dye(const struct FAshenPalette& Palette);

	TArray<FString> Outfit;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPoseableMeshComponent>> Parts;

	/** Hair whose file has no bones; it goes with the head all the same. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LooseHair;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<USceneComponent>> Grips;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<USceneComponent>> Carries;
	/** Where a carried thing hangs at rest, on the body as it stands in the file. */
	FTransform CarryRest(FName Place) const;
	/** How far what is worn stands out behind, between the shoulders. */
	float BackOut() const;

	/** The game's own hands, which its body files leave off: left then right. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Hands;

	/** What is worn on the hands, over them: left then right. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Gloves;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> GlovePaint;
	/** Its kind: cloth, leather, mail, plate, wrap or bracer; none for bare hands. */
	FString GloveKind;

	/** Puts the hands on the wrists, closed round whatever the grips hold. */
	void PlaceHands(const TMap<FName, FTransform>& Pose);

	/** Reaches the arms to where the move wants them, over whatever the animation was doing. */
	int32 Trait = 0;
	void PlantFeet(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns);
	void PlaceArms(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns, float DeltaTime);

	/** Left then right: the weapon's way and edge and the thumb's, in mesh space, and how much they count. */
	struct FArm
	{
		float Weight = 0.f;
		FVector At = FVector::ZeroVector;
		FVector Haft = FVector(0.0, 1.0, 0.0);
		FVector Edge = FVector(0.0, 0.0, -1.0);
		FVector Thumb = FVector(0.0, 1.0, 0.0);
	};
	FArm ArmNow[2];
	float ChestTwist = 0.f;
	/** Weight thrown forward (1) or drawn back, eased. */
	float Driven = 0.f;
	float HeadBack = 0.f;
	FAshenArms Wanted;
	bool bQuick = false;
	FQuat WeaponTilt = FQuat::Identity;

public:
	/** How much of the hero's weight is on the bad leg right now, 0 to 1. */
	/** Sent reeling by a blow: Way is the push in the world, and Hard is one for a heavy one. */
	void Knock(const FVector& Way, float Hard);
	float BadStep() const { return OnBadLeg; }

private:
	/** The cape is cloth, and falls as cloth does. */
	UPROPERTY(Transient)
	TObjectPtr<class UAshenCape> Cape;
	/** What carries the arms put away: a belt with its hangers, or a baldric. */
	UPROPERTY(Transient)
	TObjectPtr<class UAshenStrap> Straps;
	FString StrapsFor;
	void Buckle();

	/** How far down the cape reaches, as a share of the model's own length, and how far it is blown back. */
	float CapeLength = 0.f;
	TMap<FName, float> Scabbards;
	/** How the cape lies now, for what is slung over it: from the body's rest to the body as it is. */
	FTransform CapeLie;
	/** Whether anything rides on the back, holding the cape in. */
	bool Laden() const;

	void PlaceCape(const TMap<FName, FTransform>& Pose, const TMap<FName, FQuat>& Turns, float DeltaTime);

	/** A dodge fits the way it goes: a roll ahead, a backflip or a hop back, a cartwheel or a leap aside. */
	enum class EVault : uint8 { None, Roll, Flip, Aerial, Hop, Leap };
	EVault Vault = EVault::None;
	/** How far through it is, how long it takes, which way it goes in the world, and the way the hero keeps looking. */
	float VaultAt = 0.f, VaultTakes = 0.4f, VaultTuck = 0.f, VaultSplit = 0.f;
	FVector VaultWay = FVector::ForwardVector;
	float VaultYaw = 0.f, Faced = 0.f;
	/** Armour: 0 light, 1 middling, 2 heavy. */
	int32 VaultHeft = 0;
	void MindVault(class ACharacter* Hero);
	void Tumble(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns);

	float Limping = 0.f;
	float OnBadLeg = 0.f;

	/** For the wounded stoop and the flinch. */
	float Breath = 0.f;
	float Wounded = 0.f;
	float Flinch = 0.f;
	/** Which way the last knock came from in the body's own space, how hard it was, and how much of it is left. */
	FVector2D Reel = FVector2D::ZeroVector, ReelSpeed = FVector2D::ZeroVector;
	double LastHP = 0.0;

	/** Reference pose in mesh space, by bone name. */
	TMap<FName, FTransform> HeroRest;
	TMap<FName, FTransform> MannequinRest;
};
