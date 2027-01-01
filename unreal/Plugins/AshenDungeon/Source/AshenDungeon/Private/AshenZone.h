#pragma once

#include "CoreMinimal.h"

/** Ashen Descent's nine kinds of dungeon, three floors each and then round again. */
struct FAshenZone
{
	enum class EWall : uint8 { Stone, Rock, Basalt, Forest };
	enum class EPool : uint8 { Chasm, Water, Lava };
	enum class EWeather : uint8 { Dust, Snow, Embers, Spores, Drips };

	const TCHAR* Name;
	const TCHAR* Under;
	EWall Walls;
	EPool Pools;
	EWeather Weather;
	/** What the stone is multiplied by, the bare rock behind it, and the ground. */
	FLinearColor Stone, Rock, Ground;
	FColor Torch;
	float TorchPower;
	FLinearColor Fog;
	float FogThick;
	/** The liquid's dark, light and seam. */
	FLinearColor Deep, Light, Seam;
	/** The two colours of the gate's swirl. */
	FLinearColor Swirl, SwirlDeep;

	static const FAshenZone& Of(int32 Floor)
	{
		using W = EWall;
		using P = EPool;
		using T = EWeather;
		static const FAshenZone Zones[] = {
			{ TEXT("Ruined Halls"), TEXT("the upper halls, long fallen"), W::Stone, P::Water, T::Dust, FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.09f, 0.08f, 0.07f), FLinearColor(0.16f, 0.14f, 0.12f), FColor(255, 188, 140), 1.f,
				FLinearColor(0.02f, 0.017f, 0.014f), 0.018f, FLinearColor(0.006f, 0.02f, 0.026f), FLinearColor(0.02f, 0.075f, 0.09f), FLinearColor(0.25f, 0.4f, 0.42f), FLinearColor(0.55f, 0.25f, 1.f), FLinearColor(0.1f, 0.03f, 0.3f) },
			{ TEXT("Crystal Caverns"), TEXT("where the dark glitters"), W::Rock, P::Water, T::Drips, FLinearColor(0.8f, 0.82f, 0.95f), FLinearColor(0.075f, 0.068f, 0.068f), FLinearColor(0.1f, 0.09f, 0.085f), FColor(150, 200, 255), 0.95f,
				FLinearColor(0.01f, 0.018f, 0.03f), 0.025f, FLinearColor(0.004f, 0.03f, 0.06f), FLinearColor(0.02f, 0.14f, 0.24f), FLinearColor(0.35f, 0.75f, 1.f), FLinearColor(0.2f, 0.75f, 1.f), FLinearColor(0.02f, 0.1f, 0.35f) },
			{ TEXT("Overgrown Temple"), TEXT("the forest took it back"), W::Stone, P::Water, T::Spores, FLinearColor(0.72f, 0.95f, 0.66f), FLinearColor(0.05f, 0.075f, 0.04f), FLinearColor(0.09f, 0.13f, 0.055f), FColor(226, 236, 150), 1.f,
				FLinearColor(0.012f, 0.026f, 0.012f), 0.022f, FLinearColor(0.006f, 0.028f, 0.018f), FLinearColor(0.025f, 0.09f, 0.05f), FLinearColor(0.3f, 0.5f, 0.3f), FLinearColor(0.25f, 0.9f, 0.4f), FLinearColor(0.02f, 0.2f, 0.06f) },
			{ TEXT("Flooded Catacombs"), TEXT("the tide never left"), W::Stone, P::Water, T::Drips, FLinearColor(0.66f, 0.9f, 1.f), FLinearColor(0.05f, 0.07f, 0.08f), FLinearColor(0.09f, 0.115f, 0.125f), FColor(150, 226, 236), 0.95f,
				FLinearColor(0.008f, 0.022f, 0.03f), 0.03f, FLinearColor(0.004f, 0.035f, 0.055f), FLinearColor(0.015f, 0.13f, 0.17f), FLinearColor(0.35f, 0.8f, 0.85f), FLinearColor(0.15f, 0.8f, 0.9f), FLinearColor(0.01f, 0.13f, 0.25f) },
			{ TEXT("Frostpeak Pass"), TEXT("ice over a long way down"), W::Rock, P::Chasm, T::Snow, FLinearColor(1.15f, 1.28f, 1.5f), FLinearColor(0.21f, 0.24f, 0.3f), FLinearColor(0.42f, 0.47f, 0.55f), FColor(196, 222, 255), 1.05f,
				FLinearColor(0.05f, 0.07f, 0.1f), 0.03f, FLinearColor(0.02f, 0.08f, 0.13f), FLinearColor(0.1f, 0.3f, 0.42f), FLinearColor(0.7f, 0.9f, 1.f), FLinearColor(0.6f, 0.88f, 1.f), FLinearColor(0.08f, 0.2f, 0.45f) },
			{ TEXT("Bone Crypts"), TEXT("the dead are counted here"), W::Stone, P::Chasm, T::Dust, FLinearColor(0.82f, 0.72f, 0.95f), FLinearColor(0.055f, 0.045f, 0.065f), FLinearColor(0.095f, 0.08f, 0.11f), FColor(140, 255, 176), 0.9f,
				FLinearColor(0.018f, 0.012f, 0.028f), 0.026f, FLinearColor(0.01f, 0.03f, 0.016f), FLinearColor(0.04f, 0.13f, 0.06f), FLinearColor(0.4f, 0.8f, 0.5f), FLinearColor(0.45f, 1.f, 0.6f), FLinearColor(0.12f, 0.03f, 0.22f) },
			{ TEXT("Ember Forge"), TEXT("the dwarves dug too near the fire"), W::Basalt, P::Lava, T::Embers, FLinearColor(0.85f, 0.62f, 0.52f), FLinearColor(0.045f, 0.03f, 0.026f), FLinearColor(0.055f, 0.04f, 0.036f), FColor(255, 128, 58), 1.15f,
				FLinearColor(0.045f, 0.016f, 0.006f), 0.028f, FLinearColor(0.09f, 0.008f, 0.f), FLinearColor(0.75f, 0.12f, 0.01f), FLinearColor(1.f, 0.55f, 0.12f), FLinearColor(1.f, 0.4f, 0.08f), FLinearColor(0.35f, 0.03f, 0.f) },
			{ TEXT("Hollow Depths"), TEXT("there is less under you than you think"), W::Stone, P::Chasm, T::Dust, FLinearColor(0.62f, 0.55f, 0.85f), FLinearColor(0.035f, 0.028f, 0.055f), FLinearColor(0.07f, 0.06f, 0.1f), FColor(206, 150, 255), 0.95f,
				FLinearColor(0.02f, 0.01f, 0.04f), 0.03f, FLinearColor(0.02f, 0.004f, 0.05f), FLinearColor(0.12f, 0.03f, 0.22f), FLinearColor(0.7f, 0.4f, 1.f), FLinearColor(0.75f, 0.3f, 1.f), FLinearColor(0.1f, 0.01f, 0.25f) },
			{ TEXT("The Wildwood"), TEXT("no stone was ever laid here"), W::Forest, P::Water, T::Spores, FLinearColor(0.7f, 0.9f, 0.6f), FLinearColor(0.028f, 0.05f, 0.022f), FLinearColor(0.085f, 0.13f, 0.045f), FColor(236, 240, 170), 1.1f,
				FLinearColor(0.02f, 0.035f, 0.016f), 0.022f, FLinearColor(0.005f, 0.03f, 0.03f), FLinearColor(0.02f, 0.1f, 0.09f), FLinearColor(0.35f, 0.6f, 0.45f), FLinearColor(0.55f, 1.f, 0.45f), FLinearColor(0.03f, 0.2f, 0.04f) } };
		return Zones[(FMath::Max(Floor - 1, 0) / 3) % UE_ARRAY_COUNT(Zones)];
	}

	bool IsForest() const { return Weather == EWeather::Spores; }
};
