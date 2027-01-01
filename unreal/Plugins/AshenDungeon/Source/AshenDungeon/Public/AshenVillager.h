#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenVillager.generated.h"

/** Somebody who lives in the town: stands at work, or walks a round of the streets and stops to look about. */
UCLASS()
class ASHENDUNGEON_API AAshenVillager : public AActor
{
	GENERATED_BODY()

public:
	AAshenVillager();

	/** Dresses them and gives them their round; an empty one keeps them where they stand. */
	void Settle(const TArray<FString>& Outfit, const struct FAshenPalette& Palette, float Stature, const TArray<FVector>& InRound, float InPace, bool bInTalks,
		const FString& Called, float Broad = 1.f, int32 Trait = 0);

	/** An animal, or the Abomination, that only stands and breathes. */
	void SettleBeast(const TCHAR* Kind, float Stature);
	/** A dressed stand: it neither breathes nor looks round. */
	void HoldStill();
	UFUNCTION(BlueprintCallable, Category = "Town")
	void Greet();

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<class UAshenMonsterBody> Body;
	UPROPERTY() TObjectPtr<class UTextRenderComponent> Label;
	TArray<FVector> Round;
	int32 Next = 1;
	int32 Way = 1;
	float Pace = 0.f;
	float Rest = 0.f;
	float UntilTalk = 3.f;
	float HomeYaw = 0.f;
	bool bTalks = false;
	bool bStill = false;
	bool bBeast = false;
	/** How fast they are going now, on the way to their own pace; whether the feet are turning; and when they next look elsewhere. */
	float Going_ = 0.f, UntilLook = 2.f;
	bool bTurning = false;
};
