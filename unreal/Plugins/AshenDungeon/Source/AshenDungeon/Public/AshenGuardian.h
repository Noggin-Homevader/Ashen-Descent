#pragma once

#include "CoreMinimal.h"
#include "AshenBossComponent.h"
#include "GameFramework/Actor.h"
#include "AshenGuardian.generated.h"

class ACharacter;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPostProcessComponent;
class UStaticMeshComponent;

/** One of the twelve who hold the tenth floors: always the same one on the same floor, so its fight can be learned. */
struct FAshenGuardianDef
{
	const TCHAR* Race;
	const TCHAR* Name;
	const TCHAR* Title;
	const TCHAR* Element;
	const TCHAR* Colour;
	const TCHAR* Says;
	/** Its moves in their order: the first two open the fight and each phase adds the next. */
	TArray<const TCHAR*> Moves;

	static const FAshenGuardianDef& Of(int32 Floor);
	/** Its name, and past the twelfth what it has risen to. */
	static FString NameOn(int32 Floor);
};

/** What a Guardian's fight sets up about its hall: marked ground, safe light, anchors. It goes when the fight does. */
UCLASS(NotPlaceable)
class ASHENDUNGEON_API AAshenArena : public AActor
{
	GENERATED_BODY()

public:
	AAshenArena();
};

/**
 * A Guardian's fight, as Ashen Descent has it: a fixed round of moves instead of chance ones, each phase adding one.
 * Some are dodged, and some must be answered: stand in the light, break the anchors, strike it out of its chant.
 * It cannot be stunned; stuns, blows and broken chants fill its stagger, and full, it falls.
 * Lengths inside are in Ashen Descent's own units about the middle of the hall.
 */
UCLASS(ClassGroup = (Ashen))
class ASHENDUNGEON_API UAshenGuardianComponent : public UAshenBossComponent
{
	GENERATED_BODY()

public:
	/** Middle and Half are the hall's, in centimetres. */
	void Begin(int32 Floor, const FVector& InMiddle, const FVector2D& InHalf, TSubclassOf<ACharacter> Monsters);
	/** Set by the floor: calls its guard. */
	TFunction<void(FName, int32)> CallGuard;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual FAshenBossView View() const override;

	/** For testing: starts one of its moves at once. */
	UFUNCTION(BlueprintCallable, Category = "Guardian") bool TryMove(FName Move);
	UFUNCTION(BlueprintPure, Category = "Guardian") FString Describe() const;
	/** For testing: where the next answer is, or the hero's own place when there is none. */
	UFUNCTION(BlueprintPure, Category = "Guardian") FVector SafePlace() const;
	UFUNCTION(BlueprintPure, Category = "Guardian") TArray<AActor*> GetAnchors() const;

private:
	struct FZone { FVector2D At; float Left, Total, Radius, Hurt; };
	struct FSafe { FVector2D At; float Radius; };
	struct FLater { float In; TFunction<void()> Do; };
	struct FAnchor
	{
		TWeakObjectPtr<ACharacter> Who;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Shards;
		TWeakObjectPtr<UStaticMeshComponent> Crystal, Tether;
	};

	FVector World(const FVector2D& At, float High = 0.f) const;
	FVector2D Local(const FVector& At) const;
	FVector2D HeroAt() const;
	FVector2D HeroGoing() const;
	FVector2D BossAt() const;
	/** The nearest place that far inside the walls. */
	FVector2D Within(FVector2D At, float Margin) const;
	/** Clear floor: no pillar stands there. */
	bool IsClear(const FVector2D& At, float Radius) const;

	void SetStage();
	float StartMove(FName Move);
	void EndMove(FName Move);
	/** Called every frame of an answered move. True when it has been answered. */
	bool WatchMove(float DeltaTime);
	void Zone(const FVector2D& At, float After, float Radius, float Hurt);
	void Later(float In, TFunction<void()> Do) { Coming.Add({ In, MoveTemp(Do) }); }
	bool Able() const;
	void Share(float Part);
	float OwnForce() const;
	void Boom(const FVector2D& At, float Radius);
	void Stagger(float Amount);
	void Fall(float Seconds, const FString& Words);
	void Clear();
	void Tell(const FString& Message, float Seconds = 3.5f) const;
	void Card(const FString& Heading, const FString& Under) const;
	int32 Known() const;
	int32 Phases() const;
	int32 LivingAnchors() const;
	void DropAnchors();
	void LandZones(float DeltaTime);
	void Draw(float DeltaTime);

	const FAshenGuardianDef* Def = nullptr;
	int32 FloorNumber = 10, Tier = 1;
	FVector Middle = FVector::ZeroVector;
	FVector2D Half = FVector2D(1500.0, 1500.0);
	UPROPERTY() TSubclassOf<ACharacter> MonsterClass;

	UPROPERTY(Transient) TObjectPtr<AAshenArena> Stage;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Danger;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Haven;
	UPROPERTY(Transient) TObjectPtr<UPostProcessComponent> Dark;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shafts;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Chant;

	TArray<FZone> Zones;
	TArray<FSafe> Safe;
	TArray<FLater> Coming;
	TArray<FAnchor> Anchors;

	bool bSized = false, bAwake = false, bBerserk = false, bOver = false;
	float FightFor = 0.f, Gap = 3.2f, Turning = 0.f, Down = 0.f, Reeling = 0.f, Power = 1.f;
	int32 Step = 0, NextMove = 0;
	FName Casting;
	float CastFor = 0.f, CastTime = 1.f;
	TMap<FName, float> LastUsed;
	double SeenHP = 0.0, ChantHP = 0.0;
	float ChantStuns = 0.f, Broken = 0.f;
	float Pull = 0.f, Dim = 0.f, Alone = 0.f, Time = 0.f, UntilSign = 0.f;
	/** A charge: from one place to another. */
	float DashFor = -1.f;
	FVector2D DashFrom = FVector2D::ZeroVector, DashTo = FVector2D::ZeroVector;
};
