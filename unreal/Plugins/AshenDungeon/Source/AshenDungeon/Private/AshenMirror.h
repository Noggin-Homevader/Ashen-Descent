#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenMirror.generated.h"

class ACharacter;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** The hero as they stand, painted into the character page of the book: turned by dragging, brought near by the wheel. */
UCLASS()
class AAshenMirror : public AActor
{
	GENERATED_BODY()

public:
	AAshenMirror();

	void Watch(ACharacter* InHero);
	UFUNCTION(BlueprintCallable, Category = "Ashen") void Turn(float Degrees);
	/** 0 is head to foot, 1 is the face. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") void Near(float By);
	void SetNear(float To) { Wanted = FMath::Clamp(To, 0.f, 1.f); }
	float GetNear() const { return Wanted; }

	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Picture;

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Eye;
	TWeakObjectPtr<ACharacter> Hero;
	float Yaw = 0.f;
	float Tilt = 0.f;
	float Closeness = 0.f;
	float Wanted = 0.f;
	bool bMeshTicked = false;
	void Place();
};
