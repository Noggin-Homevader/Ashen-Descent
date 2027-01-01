#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenSparks.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;

/** The spell effects, each with its own recipe of particles. */
enum class EAshenSpell : uint8
{
	FireTrail,
	FireBurst,
	BurningGround,
	Barrier,
	Heal,
	Slash,
	HitSpark,
	BlockClang,
	ShotTrail,
	ShotBurst,
	CastFlash,
	/** A wave running out to the edge of an area. */
	Nova,
	/** Something coming down from overhead: lightning, a falling ember or icicle, a shaft of light. */
	Strike,
	/** A line of the element from one point to another. */
	Arc,
	/** Signs winding up round whoever takes a blessing. */
	Rise,
	/** Ground that stays charged for a while. */
	Field,
	/** One beat of a totem: a ring out along the ground and a breath of the element. */
	Pulse,
};

/** The element a staff or wand casts: it picks the shapes, and the two colours from the web game. */
struct FAshenLook
{
	FName Element = TEXT("Arcane");
	FLinearColor Main = FLinearColor(0.42f, 0.69f, 1.f);
	FLinearColor Second = FLinearColor(0.77f, 0.55f, 0.94f);

	/** The skill it belongs to and the tree that skill stands in, when it is one: each has an effect of its own. */
	FName Skill;
	const TMap<FName, struct FAshenTreeRow>* Tree = nullptr;
	/** The way it faces, for what has a front. */
	FRotator Way = FRotator::ZeroRotator;
	/** Main and Second are to be used as they stand. */
	bool bTinted = false;
	/** Which hit of a series this is: each comes from the other side of the last. */
	int32 Beat = 0;
	/** For what is no skill of the tree: 0 a cut, 1 a wide one, 2 from overhead, 3 a thrust, 4 a bash, 5 claws, 6 a rolling front, 7 a lash, 8 a touch. */
	int32 Blow = 0;

	static FAshenLook Of(FName Element);
};

/**
 * Spell effects carried over from the web game: camera-facing particles whose shapes (flame, smoke, spark,
 * star, rune, shock ring, crescent, ward hexagon) are drawn by the material M_AshenSpell.
 */
UCLASS()
class ASHENDUNGEON_API AAshenSparks : public AActor
{
	GENERATED_BODY()

public:
	AAshenSparks();

	/** Radius and Duration are used by the effects that last or spread; lengths are in centimetres. */
	static AAshenSparks* Play(UWorld* World, const FVector& Location, EAshenSpell Spell,
		float Radius = 0.f, float Duration = 0.f, AActor* AttachTo = nullptr, const FAshenLook* Look = nullptr);

	/** A line from one point to another, jagged for lightning. */
	static void Line(UWorld* World, const FVector& From, const FVector& To, const FAshenLook& Look);

	/** How a running effect is getting on, in words: for tests. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	static FString Ask(class UNiagaraComponent* Flow);

	/** Compiles a particle system afresh and waits for it: for the scripts that build them. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	static bool Bake(class UNiagaraSystem* System);

	/** Stops emitting; the effect removes itself once its last particle has faded. */
	void Stop();

	virtual void Tick(float DeltaSeconds) override;

private:
	/** A particle. Sizes and speeds are in the web game's units; Position is in centimetres. */
	struct FMote
	{
		int32 Type = 0;
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FLinearColor Color = FLinearColor::White;
		float Age = 0.f;
		float Life = 1.f;
		float StartSize = 4.f;
		float EndSize = 1.f;
		float Alpha = 1.f;
		float Turn = 0.f;
		float TurnRate = 0.f;
		float Drag = 1.5f;
		float Gravity = 0.f;
		float Stretch = 0.f;
		float Seed = 0.f;
		bool bFlat = false;      // lies on the floor instead of facing the camera
	};

	FMote& Add(int32 Type, const FVector& Offset, const FLinearColor& Color, float Life, float StartSize, float EndSize);
	void Burst();
	/** Short lengths of light laid end to end. */
	void Jag(const FVector& From, const FVector& To, float Stray, float Thick, float Life);
	void Emit(float DeltaSeconds, const FVector& Moved);
	void Draw();

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Quads;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;

	/** The Niagara systems at work, and those still to come: seconds left, and which. */
	UPROPERTY()
	TArray<TObjectPtr<class UNiagaraComponent>> Flows;
	TArray<TPair<float, TSharedPtr<struct FAshenFlowLayer>>> Coming;
	bool bFlowing = false;
	float Gone = 0.f;
	void Pour(const FVector& To);

	EAshenSpell Spell = EAshenSpell::HitSpark;
	FAshenLook Look;
	TArray<FMote> Motes;
	FVector LastLocation = FVector::ZeroVector;
	float Radius = 0.f;
	float Duration = 0.f;
	float Light = 0.f;
	float Age = 0.f;
	bool bStopped = false;
};
