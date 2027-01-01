#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenAura.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** The web game's ward bubble and healing light, on a sphere or a column that goes where the hero goes. */
UCLASS(NotPlaceable)
class AAshenAura : public AActor
{
	GENERATED_BODY()

public:
	AAshenAura();

	/** A ward: coloured and patterned by its element. It lasts until Stop, then swells and is gone. */
	static AAshenAura* Ward(AActor* Around, FName Element, float Duration);
	/** A wide dome over an area, for the barriers that shelter. */
	static AAshenAura* Dome(AActor* Around, FName Element, float Duration);
	/** A burst of rising light and crosses (healing), or the slow spiral of a heal over time. */
	static AAshenAura* Heal(AActor* Around, bool bOverTime, float Duration);

	/** The ward flashes: something struck it. */
	void Hit() { Struck = 1.f; }
	void Stop() { bStopped = true; }

	virtual void Tick(float DeltaSeconds) override;

private:
	static AAshenAura* Make(AActor* Around, const TCHAR* Shape, const TCHAR* Material, const FVector& Scale, float Lift, float Duration);
	void Paint(FName Element);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Skin;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Look;

	TWeakObjectPtr<AActor> Followed;
	FVector Size = FVector::OneVector;
	float Raise = 0.f;
	float Lasts = 1.f;
	float Age = 0.f;
	float Struck = 0.f;
	float Shown = 0.f;
	float Pop = 0.f;
	bool bStopped = false;
	bool bBurst = false;
};
