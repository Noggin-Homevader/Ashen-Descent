#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "AshenDrape.generated.h"

/** Something round the cloth may not pass into: a rod with rounded ends. */
struct FAshenRod
{
	FVector A, B;
	float Thick;
};

/** A cape of real cloth: gathered at the shoulders, it falls, swings and folds by its own weight. */
UCLASS()
class UAshenCape : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UAshenCape(const FObjectInitializer& Init);

	/** How far it falls from the shoulders, in centimetres. */
	void Cut(float Length);
	/** Body carries a point of the resting figure to where it is now; rods and body are both in this component's own space. */
	void Fall(const FTransform& Body, const TArray<FAshenRod>& Rods, float Pressed, float DeltaTime);
	void Dye(const FLinearColor& Cloth, const FLinearColor& Trim);

private:
	static constexpr int32 Wide = 19, Tall = 25;
	struct FTie { int32 A, B; float Rest, Pull; };
	FVector Hung(int32 I, int32 J) const;
	void Draw(const FTransform& Space);
	float Long = 0.f;
	bool bFresh = true;
	double Clock = 0.0;
	TArray<FVector> Now, Was, Pins;
	TArray<FTie> Ties;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Paint;
};

/** Straps of leather with their buckles, cut to whatever is worn: a sword belt with its hangers, or a baldric across the chest. */
UCLASS()
class UAshenStrap : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UAshenStrap(const FObjectInitializer& Init);

	/** Where a scabbard hangs: its mouth and the way it runs. */
	struct FHung { FVector Mouth, Along; float Length = 90.f; bool bLeft = true; };
	void Cut(const TArray<FString>& Outfit, const TArray<FHung>& Hung, bool bBelt, bool bBaldric, bool bCaped);
	void Dye(const FLinearColor& Leather, const FLinearColor& Metal);

	/** How far what is worn stands out at the left hip (0) and on round toward the front, by 15 degrees. */
	static void Girth(const TArray<FString>& Outfit, float (&Hip)[24], float (&Across)[24]);

private:
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Paint;
};
