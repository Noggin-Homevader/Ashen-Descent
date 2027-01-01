#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AshenPet.generated.h"

/** A companion that stays by the hero and attacks what comes near. Monsters turn on it when it angers them more than the hero does. */
UCLASS()
class ASHENDUNGEON_API AAshenPet : public ACharacter
{
	GENERATED_BODY()

public:
	AAshenPet();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pet") FName Kind;
	/** Attacks landed since it appeared. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pet") int32 Bites = 0;

	/** Builds its body and takes its numbers from DT_Pets and DT_Monsters. */
	void Setup(FName InKind, const TCHAR* Model = nullptr, const FString& Called = FString());

	/** What a called one is beneath its borrowed shape: its size, its colours and what it carries. */
	void Guise(FName Called, FName Element);

	virtual void Tick(float DeltaSeconds) override;

	/** Struck by a monster: a share of what it can take. Worn out, it lies down a while, or is gone if it was only called. */
	void Wound(float Hard, bool bWeakly);
	bool IsDown() const { return Down > 0.f; }
	/** How much anger a point of its damage raises. */
	float Provokes() const;
	/** What is left of it, from nought to one. */
	float Life() const { return Health; }
	FString CalledName;

private:
	/** The share of its health it knits back each second, fighting or not. */
	float Mends = 0.f;
	float Health = 1.f, Down = 0.f, Unhurt = 0.f, Hardy = 1.f;
	UPROPERTY() TObjectPtr<class UTextRenderComponent> Name3D;

	/** Which place in the company behind the hero is this one's, counting from the nearest. */
	int32 PlaceInCompany() const;
	/** A push away from any other companion standing too close. */
	FVector ElbowRoom() const;

	/** How much ground it takes up. */
	float Girth = 55.f;
	/** The one the hero keeps, who stands nearest; the called ones fall in behind. */
	bool bCalled = false;
	int32 Order = 0;
	bool bSettled = false;
	/** The way the company faces: the way the hero last walked. */
	float Heading = 0.f;
	bool bHeading = false;

	/** Shoots, mends or only draws the eye. */
	FName Trade, Magic;
	float UntilMend = 2.f;
	float Damage = 1.f;
	float AttackEvery = 1.f;
	float UntilBite = 0.f;
	/** A.D gives each beast three: a blow, a cry, and something it does by itself. */
	void Talents(class ACharacter* Prey, class ACharacter* Master, float DeltaSeconds);
	float Rest[3] = { 2.f, 4.f, 3.f };
	float Fierce = 0.f, Unseen = 0.f;
};
