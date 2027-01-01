#pragma once

#include "CoreMinimal.h"

/** How what the hero carries is held. */
enum class EAshenHold : uint8
{
	OneHand,
	SwordShield,
	TwoSword,
	TwoAxe,
	Scythe,
	Spear,
	Daggers,
	Staff,
	Wand,
	Bow,
	Crossbow,
};

/** What the arms are doing. */
enum class EAshenMove : uint8
{
	/** Dodging or dead: the arms are left to the animation. */
	None,
	Guard,
	Swing,
	Block,
	Drink,
	/** The hand goes to where the weapon rides, to draw it or put it away. Step 0 is the hip, 1 the back. */
	Stow,
	/** At work with the hands. Step 0 chops, 1 swings a pick, 2 reaps, 3 casts a line, 4 waits on it, 5 strikes, 6 reels in, 7 stirs a pot. */
	Work,
};

/** One hand, measured from the middle of the shoulders: X forward, Y to the hero's right, Z up, in centimetres. */
struct FAshenHandPose
{
	/** False leaves this arm to the walking and standing animation. */
	bool bUse = false;
	/** Where the middle of the fist is. */
	FVector At = FVector::ZeroVector;
	/** Which way the weapon runs from the fist to its point or head; a shield's face. */
	FVector Haft = FVector(1.0, 0.0, 0.0);
	/** Which way its edge looks. */
	FVector Edge = FVector(0.0, 0.0, -1.0);
	/** Which way the thumb side of the fist is. */
	FVector Thumb = FVector(1.0, 0.0, 0.0);
};

struct FAshenArms
{
	FAshenHandPose Right, Left;
	/** Turn of the chest, degrees to the right. */
	float Twist = 0.f;
	/** The body's weight in a blow: below nothing drawn back, 1 all the way through onto the front foot. */
	float Drive = 0.f;
	/** Head tipped back, degrees. */
	float HeadBack = 0.f;
};

namespace AshenMoves
{
	/** How long drinking takes, in seconds. */
	constexpr float DrinkTime = 1.15f;
	/** And drawing a weapon or putting it away: it changes places halfway. */
	constexpr float StowTime = 0.42f;

	/** The arms at a moment of a move. Time is in the swing's own seconds, or seconds since the flask came out. */
	FAshenArms Sample(EAshenHold Hold, EAshenMove Move, int32 Step, float Time, int32 After = INDEX_NONE);
}
