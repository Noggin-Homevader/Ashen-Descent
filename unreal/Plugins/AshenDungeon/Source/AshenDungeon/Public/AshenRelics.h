#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "AshenRelics.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** The colours a relic wears: the tint of its stone, its light, and the dark behind the light. */
struct FAshenRelicLook
{
	FLinearColor Stone = FLinearColor::White;
	FLinearColor Light = FLinearColor(1.f, 0.33f, 0.06f);
	FLinearColor Deep = FLinearColor(0.2f, 0.02f, 0.005f);
	float Moss = 0.6f;
	bool bFlames = true;
};

/**
 * The portal: a ring of rune-cut stones on its dais, iron claws that hold the swirl, chained pylons, braziers, and the
 * splinters that float about it. Shut, its signs are dark; opened, they wake one after another and the swirl tears open.
 */
UCLASS()
class ASHENDUNGEON_API UAshenPortal : public USceneComponent
{
	GENERATED_BODY()

public:
	UAshenPortal();

	/** Puts one up on an actor. Its X axis is the way one walks through it; At is the ground at its middle. */
	static UAshenPortal* Raise(AActor* Owner, const FTransform& At, const FAshenRelicLook& Look, bool bOpen, bool bGuarded = true);

	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetOpen(bool bOpen);
	bool IsOpen() const { return bIsOpen; }
	/** The middle of the swirl. */
	FVector Heart() const;
	void Clear();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Build(const FAshenRelicLook& Look, bool bGuarded);

	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Skins;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Swirl;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Sheet;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Floating;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Motes;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lamps;
	TArray<FVector> Seeds;
	bool bIsOpen = false;
	/** How far open it is, how far awake its signs are, and what is left of the flash of its opening. */
	float Open = 0.f, Awake = 0.12f, Flash = 0.f, Time = 0.f;
};

/** The save crystal in its gazebo: a crystal hung in turning rings above a pedestal, and the light it sends up when a tale is set down. */
UCLASS()
class ASHENDUNGEON_API UAshenShrine : public USceneComponent
{
	GENERATED_BODY()

public:
	UAshenShrine();

	static UAshenShrine* Raise(AActor* Owner, const FTransform& At, const FAshenRelicLook& Look);

	/** Sets the tale down: the floor's signs wake, rings of light run out, a shaft goes up through the roof and motes go to the hero. */
	UFUNCTION(BlueprintCallable, Category = "Shrine")
	void Save(AActor* Hero);
	bool IsSaving() const { return Since >= 0.f && Since < Lasts; }
	static constexpr float Lasts = 3.2f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Build(const FAshenRelicLook& Look);

	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Skins;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Beam;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Rings;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Hoops;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Motes;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Lamp;
	TWeakObjectPtr<AActor> Keeper;
	TArray<FVector> Seeds;
	float Since = -1.f, Time = 0.f, Turn = 0.f;
};

/**
 * The healing fountain's living water: a ball of it held in a ward over the cradle, threads that circle it, streams that wind
 * up from the basin, drops that fall back, and the signs of life, tide, insight and clarity. Whoever stays by it is restored.
 */
UCLASS()
class ASHENDUNGEON_API UAshenFountain : public USceneComponent
{
	GENERATED_BODY()

public:
	UAshenFountain();

	/** At is the ground at the fountain's middle. */
	static UAshenFountain* Raise(AActor* Owner, const FVector& At);

	/** How near one must be to be restored, and to drink. */
	static constexpr float Reaches = 670.f;
	static constexpr float Drinks = 560.f;
	bool Near(const FVector& Location, float Far) const;
	UFUNCTION(BlueprintCallable, Category = "Fountain")
	void Drink(AActor* Hero);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FThreads;
	static constexpr int32 Falling = 11;
	static constexpr int32 Splash = 5;
	void Build();
	void Restore(float DeltaTime);

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Water;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ward;
	UPROPERTY(Transient) TObjectPtr<class UProceduralMeshComponent> Threads;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Runes;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Lamp;
	TWeakObjectPtr<AActor> Guest;
	FVector LastTo = FVector::ZeroVector;
	float Time = 0.f, Reached = 0.f, HealthOn = 0.f, ManaOn = 0.f, Drinking = 0.f;
	bool bTold = false;
};
