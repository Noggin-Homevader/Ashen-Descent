#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenCourt.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/** Water anywhere: found by what it is painted with, so that a line can be cast into all of it. */
namespace AshenWaters
{
	/** Water that is only painted on the ground, as the towns' canal and harbour are: its extent, its top being the surface. */
	void Know(UWorld* World, const FBox& Body);
	/** Whether there is open water at a place, and how high it stands. */
	bool At(UWorld* World, const FVector& Where, double& Level);
	/** The best place to cast from here, looking that way. */
	bool Before(UWorld* World, const FVector& From, const FVector& Way, FVector& Out);
}

/** Water that stirs: the rare ones feed here. */
UCLASS()
class AAshenFishSpot : public AActor
{
	GENERATED_BODY()

public:
	AAshenFishSpot();
	static AAshenFishSpot* Stir(UWorld* World, const FVector& Water);
	/** Puts some about on whatever water can be reached from land near a place. */
	static int32 Scatter(UWorld* World, const FVector& About, float Reach, int32 Count);
	/** The nearest that a line from here would reach. */
	static AAshenFishSpot* Near(UWorld* World, const FVector& From, float Reach);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Fish;
	float UntilRing = 0.f, UntilLeap = 3.f, Leap = -1.f, Way = 0.f;
};

/** The artisans' court: the market's stalls, and a place to work for every trade of the hands. */
UCLASS()
class AAshenCourt : public AActor
{
	GENERATED_BODY()

public:
	AAshenCourt();

	/** What can be done at a place in it. */
	struct FPlace
	{
		FVector At;
		float Reach;
		/** The page it opens, or nothing for something to gather. */
		FName Page;
		FString Tab, Say;
		/** 0 ore, 1 timber, 2 herbs; what it gives, how hard it is, and when it has grown back. */
		int32 Kind = -1;
		FName Gives;
		int32 Rank = 1;
		TWeakObjectPtr<UStaticMeshComponent> Seen;
		float Back = 0.f;
	};

	/** Lays it out. Middle is where the pool, the yards and the stalls stand about; everything finds its own ground. */
	void Lay(int32 Town, const FTransform& Middle, const FTransform& Market);
	/** Where whoever keeps a stall stands, and which way they look: eight in the market and the fishmonger. */
	bool Counter(int32 Which, FVector& At, float& Yaw) const;
	int32 PlaceAt(const FVector& Where) const;
	const FPlace& Get(int32 Index) const { return Places[Index]; }
	/** Takes what grows there. Says what was got. */
	FString Reap(int32 Index);
	void Hide(bool bAway);
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;

private:
	UStaticMeshComponent* Put(const FString& Model, double Ahead, double Right, float Yaw, float Size = 1.f, bool bSolid = true, FVector* Where = nullptr);
	void Grow(int32 Kind, double Ahead, double Right, int32 Town);
	TArray<FPlace> Places;
	/** How far off the ground things are put, for what stands on a floor of its own. */
	double Raised = 0.0;
	FTransform MarketFrame;
	FTransform Frame;
};
