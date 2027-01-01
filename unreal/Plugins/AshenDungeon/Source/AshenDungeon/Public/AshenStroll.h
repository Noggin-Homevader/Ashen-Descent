#pragma once

#include "CoreMinimal.h"

/** How townsfolk stand, walk, look about and talk with their hands: a person's own recorded walk and stance, carried onto the game's figures. */
namespace AshenStroll
{
	struct FAct
	{
		/** Seconds since they came, and how far round the walk's two steps they are, from nought to one. */
		float Time = 0.f, Phase = 0.f;
		/** Standing (0) to walking (1). */
		float Moving = 0.f;
		/** Which gesture, how far through it, or below nothing for none. */
		int32 Gesture = 0;
		float Through = -1.f;
		/** Where the eyes are, in degrees to the left and up. */
		float Aside = 0.f, Up = 0.f;
		/** Set by Pose: how far each hand is raised, left then right. */
		float Raised[2] = { 0.f, 0.f };
	};
	/** Rest and Out are the figure's bones in its own space, by name. False when the walk is not there to copy. */
	bool Pose(FAct& Act, const TArray<TPair<FName, FTransform>>& Rest, TMap<FName, FTransform>& Out);
	/** Centimetres the walk covers in both its steps, for a figure of ordinary height. */
	float Stride();
	constexpr int32 Gestures = 6;
	constexpr float GestureSeconds = 3.4f;
}
