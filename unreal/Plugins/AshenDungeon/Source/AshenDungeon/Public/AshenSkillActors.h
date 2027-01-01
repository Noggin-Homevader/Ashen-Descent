#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenSparks.h"
#include "AshenSkillActors.generated.h"

class ACharacter;

class UStaticMeshComponent;

/** A bolt that flies forward and hurts the first enemy it reaches. */
UCLASS()
class ASHENDUNGEON_API AAshenBolt : public AActor
{
	GENERATED_BODY()

public:
	AAshenBolt();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	float Damage = 2.f;
	float Speed = 1800.f;
	/** A monster's shot: it hurts the player instead of the monsters. */
	bool bHostile = false;
	/** A staff's or wand's shot: smaller, in its element's colours, and it flies for Range centimetres. */
	bool bCast = false;
	FAshenLook Look;
	float Range = 0.f;
	float Knockback = 0.f;
	/** An arrow or a crossbow bolt, seen as one. */
	bool bArrow = false;
	/** Passes through the enemies it hits. */
	bool bPierce = false;
	/** When set, the skill decides what a hit does; otherwise it is plain damage. */
	TFunction<void(ACharacter*)> OnHit;

	static void FireAtPlayer(APawn* Shooter, const FVector& From, const FRotator& Aim, float Damage, float Speed, bool bArrow = false, FName Element = NAME_None);

private:
	TSet<TWeakObjectPtr<ACharacter>> Struck;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ball;

	UPROPERTY()
	TObjectPtr<AAshenSparks> Trail;
};

/** A disc on the floor that hurts enemies standing on it. With no damage it is only a flash. */
UCLASS()
class ASHENDUNGEON_API AAshenZone : public AActor
{
	GENERATED_BODY()

public:
	AAshenZone();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(float InRadius, float InDamage, float InInterval, float Duration, const FLinearColor& Color);

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Disc;

	float Radius = 250.f;
	float Damage = 0.f;
	float Interval = 1.f;
	float UntilNext = 0.f;
};
