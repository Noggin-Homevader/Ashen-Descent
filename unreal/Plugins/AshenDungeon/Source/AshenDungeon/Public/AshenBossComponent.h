#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AshenRaid.h"
#include "AshenBossComponent.generated.h"

class UStaticMeshComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FAshenBossPhaseChanged, int32 /*Phase*/);

/**
 * Turns an enemy into a floor boss: three phases by health, and a ground slam that is marked on the floor
 * before it lands so it can be dodged.
 */
UCLASS(ClassGroup = (Ashen), meta = (BlueprintSpawnableComponent))
class ASHENDUNGEON_API UAshenBossComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAshenBossComponent();

	UPROPERTY(EditAnywhere, Category = "Boss")
	float SlamDamage = 3.f;

	UPROPERTY(EditAnywhere, Category = "Boss")
	float SlamRadius = 300.f;

	UPROPERTY(EditAnywhere, Category = "Boss")
	float SlamWindUp = 1.2f;

	/** Seconds between slams in each of the three phases. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	FVector SlamInterval = FVector(6.f, 4.5f, 3.f);

	/** The boss's own moves from DT_Bosses, used in turn between slams. */
	TArray<FName> Skills;

	/** Set by the floor: calls more minions. */
	TFunction<void(int32)> Summon;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WarningMaterial;

	FAshenBossPhaseChanged OnPhaseChanged;

	int32 GetPhase() const { return Phase; }
	/** What the screen shows of it, once the fight has begun. */
	virtual FAshenBossView View() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartSlam(const FVector& Target);
	void LandSlam();
	void ClearWarning();
	void UseSkill(FName Skill);
	/** The skill being cast, and how far along it is. */
	FName Casting;
	float CastFor = 0.f, CastTime = 1.f, WindUpTotal = 1.f;
	bool bMet = false;

	float SkillCooldown = 5.f;
	int32 NextSkill = 0;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Warning;
	UPROPERTY() TObjectPtr<class AAshenOmen> Omen;
	/** The element of its magic. */
	FName Own() const;

	int32 Phase = 1;
	float SlamCooldown = 3.f;
	float LandRadius = 300.f;
	float LandDamage = 3.f;
	float WindUpLeft = 0.f;
	FVector SlamLocation = FVector::ZeroVector;
};
