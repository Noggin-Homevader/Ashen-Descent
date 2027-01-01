#pragma once

#include "CoreMinimal.h"

/** Levels and threat ranks, F to SSS, by the floor. */
namespace AshenRanks
{
	/** The level somebody normally has on a floor: three to a floor. */
	int32 LevelOf(int32 Floor);
	/** The rank most of a floor's monsters have: 0 is F, 8 is SSS. */
	int32 HomeOf(int32 Floor);
	const TCHAR* Letter(int32 Rank);
	FLinearColor Hue(int32 Rank);
	/** Red for a level well above the hero's, grey for one far below. */
	FLinearColor LevelHue(int32 Level, int32 Hero);
	/** How much more is learned from one that stands this far above its floor. */
	float Worth(int32 Above);
	/** Plain blows a monster of the floor's own rank takes, as the player has chosen it. */
	float HomeBlows();
}
