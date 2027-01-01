#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenShop.generated.h"

/**
 * The inside of one of the town's shops, as Ashen Descent builds it: its own room, wares, lamps and keeper, put up when the
 * hero goes through the door and taken away when they leave.
 */
UCLASS()
class ASHENDUNGEON_API AAshenShop : public AActor
{
	GENERATED_BODY()

public:
	AAshenShop();

	/** A shop as the street sees it. */
	struct FDoor
	{
		FName Id;
		FString Title;
		/** Where its door is, in the town's own space, and the way the street lies. */
		FVector At = FVector::ZeroVector;
		float StreetYaw = 0.f;
	};
	static const TArray<FDoor>& Doors();

	/** Furnishes the room. False if there is no such shop. */
	bool Furnish(FName Id);

	/** Something in the room to walk up to and use, and the page it opens. */
	struct FBench { FName Key; FVector At; float Reach; FString Tab, Say; };
	const FBench* BenchAt(const FVector& Location) const;
	const TArray<FBench>& GetBenches() const { return Benches; }

	/** Just inside the door, looking to the counter. */
	FTransform Entry(float HalfHeight) const;
	/** Whether somebody here can speak with the keeper. */
	bool AtCounter(const FVector& Location) const;
	/** Near the door, and out through it. */
	bool AtDoor(const FVector& Location) const;
	bool PastDoor(const FVector& Location) const;

	UPROPERTY(VisibleAnywhere, Category = "Shop") FName Shop;
	UPROPERTY(VisibleAnywhere, Category = "Shop") FString Title;
	UPROPERTY(VisibleAnywhere, Category = "Shop") FString Keeper;
	UPROPERTY(VisibleAnywhere, Category = "Shop") FString Trade;
	UPROPERTY(VisibleAnywhere, Category = "Shop") FString Quote;
	/** What the keeper does: 0 talks, 1 sells, 2 keeps the stash, 5 keeps beasts. */
	UPROPERTY(VisibleAnywhere, Category = "Shop") int32 Business = 0;

	/** The keeper turns their hand to the hero. */
	void Greet();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FVector Place(double X, double Z, double Up) const;
	class UStaticMeshComponent* Model(const FString& Name, bool bSolid, bool bShadow);

	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Lamps;
	UPROPERTY(Transient) TArray<TObjectPtr<class AAshenVillager>> People;
	TArray<FBench> Benches;
	/** The rooms made for this version, and not the ones carried over. */
	bool bNew = false;
	class UStaticMeshComponent* Craft(const FString& Name, bool bSolid);
	TArray<float> Glow;
	double Wide = 640.0;
	double Deep = 540.0;
	double Scale = 4.4668;
	FVector Counter = FVector::ZeroVector;
	float UntilShade = 0.f;
	float Time = 0.f;
};
