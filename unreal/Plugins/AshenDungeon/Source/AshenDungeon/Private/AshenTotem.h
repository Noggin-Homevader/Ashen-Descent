#pragma once

#include "CoreMinimal.h"
#include "AshenSparks.h"
#include "GameFramework/Actor.h"
#include "AshenTotem.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** A totem driven into the ground by a skill: it stands as long as the skill lasts and beats its power outward. */
UCLASS()
class AAshenTotem : public AActor
{
	GENERATED_BODY()

public:
	AAshenTotem();

	/** The model for a skill of this name, or none if it plants no totem. */
	static const TCHAR* ModelFor(const FString& Skill);
	/** Plants one. The look sets its colours, its beat and what it does to the ground about it. */
	static AAshenTotem* Plant(UWorld* World, const FVector& Ground, const FString& Skill, const FAshenLook& Look, float Radius, float Seconds);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pole;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	FAshenLook Look;
	FVector Ground = FVector::ZeroVector;
	float Radius = 350.f, Lasts = 6.f, Age = 0.f, UntilBeat = 0.35f, UntilArc = 0.5f;
	bool bCrackles = false;
};
