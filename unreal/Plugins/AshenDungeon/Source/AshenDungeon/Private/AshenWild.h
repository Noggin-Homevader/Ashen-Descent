#pragma once

#include "CoreMinimal.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** The open-air places: about half the floors are under the sky. Which floor is which goes by its number alone, as in A.D. */
struct FAshenWild
{
	enum class ELie : uint8 { Moor, Dunes, Snow, Mire };

	const TCHAR* Key;
	ELie Lie;
	const TCHAR* Name;
	const TCHAR* Words;
	/** Colours of the sky from the top down, of the haze, the far hills and the sun. */
	const TCHAR* Top;
	const TCHAR* Mid;
	const TCHAR* Fog;
	const TCHAR* Far;
	const TCHAR* SunColour;
	/** The sun's height as a sine, and its place round the compass in turns. */
	float SunHigh, SunTurn, SunPower, AirPower;
	/** How cloudy, how high the far hills stand, and how they are cut. */
	float Cloud, Hills;
	float FogThick, FogFrom;
	/** The ground: three shades of the way itself, the bare earth, and what grows over it. */
	const TCHAR* Ground[2];
	const TCHAR* Dirt;
	const TCHAR* Over;
	/** The gate's swirl. */
	const TCHAR* Glow;
	/** A mountain, climbed from its foot to its top. */
	bool bPeak = false;

	static const FAshenWild* Of(int32 Floor);
	static const FAshenWild* Named(const FString& Key);
};

namespace AshenWild
{
	/** A.D's colours are written as they look on screen. */
	inline FLinearColor Seen(const TCHAR* Code) { return FLinearColor(FColor::FromHex(Code)); }

	enum class EWater : uint8 { Clear, Mire, Tarn, Oasis, Ice };
	/** Water to be seen into. */
	UMaterialInstanceDynamic* Water(UObject* Outer, EWater Kind);

	/** One kind of thing that grows or lies about, many times over, each with two colours of its own. */
	struct FKind
	{
		/** How much snow lies on it. */
		float Snow = 0.f;
		TArray<FTransform> Places;
		TArray<FLinearColor> First, Second;
	};
	enum class ESort : uint8 { Tree, Bush, Low, Stone, Cliff, Far };
	UInstancedStaticMeshComponent* Plant(AActor* Owner, const TCHAR* Name, ESort Sort, const FKind& Kind);

	/** Timber worth felling, as a living tree of its wood. Rank runs from one to five. */
	/** The tree that stands in a town under one of A.D's names, or nothing when that kind keeps its own shape. */
	UInstancedStaticMeshComponent* TownTree(AActor* Owner, const FString& Kind, const TArray<FTransform>& Places);

	UInstancedStaticMeshComponent* Timber(AActor* Owner, int32 Rank, const FTransform& At, bool bFelled = false);

	/** Smooth unevenness from nought to one, the same as A.D's. */
	double Noise(double X, double Z);
}
