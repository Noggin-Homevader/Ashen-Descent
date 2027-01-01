#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenKin.generated.h"

class UAshenKitComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** A.D's elemental kinds of monster: a wolf of fire, a frost jelly, the six elementals. Each has its own names, colours, strength, and something it leaves on whom it strikes. */
struct FAshenKin
{
	const TCHAR* Race;
	FName Element;
	/** The common one, and one that leads. */
	const TCHAR* Names[2];
	const TCHAR* Light;
	/** burn, chill, shock, poison or drain. */
	const TCHAR* Effect;
	float Health, Harm, Pace;
	/** A body of its own, for the elementals. */
	const TCHAR* Model;

	/** One for this race, or none: likelier the deeper it is, and the place has its say. */
	static const FAshenKin* Pick(FName Race, int32 Floor, const FString& Place);
	static const FAshenKin* Named(const FString& Name);
	static TArray<const FAshenKin*> OfRace(FName Race);
	/** What its page in the bestiary is kept under. */
	FName Page() const { return FName(*FString::Printf(TEXT("kin:%s:%s"), Race, *Element.ToString())); }
	/** What its body is washed with, over its own paint. */
	FLinearColor Dye() const;
	FLinearColor Glow() const;
	/** What its blow leaves behind. */
	void Touch(UAshenKitComponent& Kit, float Damage, AActor* From) const;
};

/** Acid left on the ground where a slime came down: it slows and burns whoever stands in it. */
UCLASS()
class AAshenAcid : public AActor
{
	GENERATED_BODY()

public:
	AAshenAcid();
	static void Spill(UWorld* World, const FVector& Ground, float Radius, float Harm, const FLinearColor& Colour);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pool;
	float Radius = 150.f, Harm = 0.1f, Age = 0.f, UntilBite = 0.3f;
	FLinearColor Hue;
};

namespace AshenGel
{
	/** See-through gel of a colour, for bodies, arms and pools. */
	UMaterialInstanceDynamic* Paint(UObject* Owner, const FLinearColor& Colour, float Thick = 1.f);
	class UStaticMesh* Piece(const TCHAR* Name);
}
