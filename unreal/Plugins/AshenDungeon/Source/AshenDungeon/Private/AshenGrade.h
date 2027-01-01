#pragma once

#include "CoreMinimal.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"

/** The finish laid over the picture, after Ashen Descent's own: deep corners, warm light and cool shadow. */
namespace AshenGrade
{
	enum class EMood : uint8 { Dusk, Indoors, Dungeon, Day };

	inline UPostProcessComponent* Add(AActor* Owner, EMood Mood)
	{
		UPostProcessComponent* Finish = NewObject<UPostProcessComponent>(Owner);
		Finish->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Finish->SetupAttachment(Owner->GetRootComponent());
		Finish->bUnbound = true;
		FPostProcessSettings& Look = Finish->Settings;
		Look.bOverride_VignetteIntensity = true;
		Look.VignetteIntensity = Mood == EMood::Day ? 0.35f : Mood == EMood::Dusk ? 0.55f : 0.65f;
		Look.bOverride_BloomIntensity = true;
		Look.BloomIntensity = Mood == EMood::Day ? 0.55f : 0.8f;
		Look.bOverride_ColorContrast = true;
		Look.ColorContrast = FVector4(1.0, 1.0, 1.0, Mood == EMood::Dungeon ? 1.06 : 1.12);
		Look.bOverride_ColorSaturation = true;
		Look.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.08);
		// Lantern light goes amber; what it does not reach goes towards violet.
		Look.bOverride_ColorGainHighlights = true;
		Look.ColorGainHighlights = FVector4(1.04, 1.0, 0.94, 1.0);
		Look.bOverride_ColorGainShadows = true;
		Look.ColorGainShadows = Mood == EMood::Indoors ? FVector4(1.0, 0.95, 0.97, 1.0) : Mood == EMood::Day ? FVector4(0.98, 0.98, 1.03, 1.0) : FVector4(0.96, 0.93, 1.06, 1.0);
		Look.bOverride_Sharpen = true;
		Look.Sharpen = 0.6f;
		Finish->RegisterComponent();
		return Finish;
	}

	/** Lets the lamps nearest a point throw shadows, and the rest only light. */
	inline void Shade(const TArray<TObjectPtr<UPointLightComponent>>& Lamps, const FVector& About, int32 Most)
	{
		TArray<TPair<double, UPointLightComponent*>> Near;
		for (UPointLightComponent* Lamp : Lamps)
		{
			if (IsValid(Lamp))
			{
				Near.Emplace(FVector::DistSquared(Lamp->GetComponentLocation(), About), Lamp);
			}
		}
		Near.Sort([](const TPair<double, UPointLightComponent*>& A, const TPair<double, UPointLightComponent*>& B) { return A.Key < B.Key; });
		for (int32 Index = 0; Index < Near.Num(); ++Index)
		{
			const bool bShade = Index < Most;
			if (bool(Near[Index].Value->CastShadows) != bShade)
			{
				Near[Index].Value->SetCastShadows(bShade);
			}
		}
	}
}
