#pragma once

#include "CoreMinimal.h"
#include "AshenSparks.h"

class UNiagaraComponent;
struct FAshenTreeRow;

/** Spell effects made of Niagara's particles: sparks, simulated fluid, fluid lying on the ground, and cords of light, water or root. */
namespace AshenFlow
{
	enum class EStuff : uint8 { Motes, Fluid, Flat, Cord };

	/** The forms particles are born in. They match the numbers in the particle systems. */
	enum EForm { Ball, Ring, Disc, Sweep, Line, Helix, Petals, Posts, Arms, Figure, Cage, Fan };

	/** One system's worth of an effect. Lengths in centimetres, times in seconds. */
	struct FLayer
	{
		EStuff Stuff = EStuff::Motes;
		/** The simulated sheet the fluid is drawn from. */
		const TCHAR* Sheet = TEXT("flame");
		EForm Form = Ball;
		float Reach = 60.f, Height = 0.f, Folds = 3.f;
		float Out = 0.f, Up = 0.f, Along = 0.f, Swirl = 0.f;
		float Drag = 1.5f, Fall = 0.f, Curl = 100.f, Grain = 8.f;
		float Size = 10.f, SizeEnd = 2.f, Stretch = 0.f, Turn = 0.f;
		float Life = 0.8f, Spread = 0.4f, FadeIn = 0.06f, Flicker = 0.f;
		/** Pull toward the middle, wander at birth, how fast the sheet plays, and the material's own mode. */
		float Pull = 0.f, Wander = 0.f, Speed = 1.f, Mode = 0.f;
		FLinearColor Hot = FLinearColor::White, Cool = FLinearColor::Black;
		float Glow = 4.f;
		int32 Count = 0;
		float Rate = 0.f, Flow = 0.05f, Delay = 0.f;
		FVector To = FVector::ZeroVector;
		FVector Offset = FVector::ZeroVector;
		FRotator Way = FRotator::ZeroRotator;

		/** What the eye can tell apart, as words: for checking that no two skills are alike. */
		FString Sign() const;
	};

	/** The layers of an effect: its element sets the stuff, its name the form, and its place among its own kind the rest. */
	TArray<FLayer> Compose(EAshenSpell Spell, const FAshenLook& Look, float Reach, float Duration, const FVector& To = FVector::ZeroVector);

	UNiagaraComponent* Spawn(UWorld* World, USceneComponent* On, const FVector& At, const FLayer& Layer);
	bool Ready();
}
