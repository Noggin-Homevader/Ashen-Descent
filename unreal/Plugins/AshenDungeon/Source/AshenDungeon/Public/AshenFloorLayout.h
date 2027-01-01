#pragma once

#include "CoreMinimal.h"

enum class EAshenCell : uint8
{
	Floor,
	Wall,
	Pit,
	Pillar,
	Stairs
};

struct FAshenRoom
{
	int32 X0 = 0;
	int32 Y0 = 0;
	int32 Width = 0;
	int32 Length = 0;

	int32 CenterX() const { return X0 + Width / 2; }
	int32 CenterY() const { return Y0 + Length / 2; }
};

/** A walkway on corbels along a wall, and the stair that climbs to it. */
struct FAshenGallery
{
	/** The first cell of the stair, the way it climbs, and the way to its wall. */
	FIntPoint From = FIntPoint::ZeroValue, Along = FIntPoint::ZeroValue, ToWall = FIntPoint::ZeroValue;
	/** Three cells of stair, and then the walkway up to and with this one. */
	int32 Last = 0;
	int32 Room = 0;

	FIntPoint Cell(int32 Index) const { return From + Along * Index; }
};

/**
 * Grid layout of one dungeon floor: a chain of rooms joined by corridors, from the entrance to the boss room.
 * X runs across the floor and Y runs from the entrance towards the stairs.
 */
struct FAshenFloorLayout
{
	static constexpr int32 SizeX = 40;
	static constexpr int32 SizeY = 72;
	static constexpr int32 StairSize = 3;

	TArray<EAshenCell> Cells;
	TArray<FAshenRoom> Rooms; // first is the entrance, last is the boss room
	FIntPoint Start = FIntPoint::ZeroValue;
	FIntPoint StairsMin = FIntPoint::ZeroValue; // lowest corner of the stairwell

	/** A Guardian's floor is short: the way in, a hall, and the great chamber. */
	void Generate(int32 Seed, bool bGuardian = false);
	/** Wears the edges away, as open country has them. Only ever opens cells, so every way stays a way. */
	void Weather(int32 Seed);
	/** Opens the land about the ways, as far as Reach cells, and leaves islands standing in it. What was a way stays one, and nothing opened is cut off. */
	void Spread(int32 Seed, float Reach, float Islands);

	// ---- two heights, as in Ashen Descent: whole rooms share a level, and a stairway joins the two in a clean stretch of corridor
	/** How far the upper level stands over the lower, and a gallery over its room, in cells. */
	static constexpr float Rise = 0.8f, GalleryRise = 2.4f;
	/** Settles which rooms stand high and where the stairways go. A floor where none fit stays level. */
	void RaiseLevels(int32 Seed);
	/** Finds walls with room for a gallery. */
	void PlanGalleries(int32 Seed, float Chance);

	/** The height at the middle of a cell, and at its lowest side, in cells. */
	float HeightAt(int32 X, int32 Y) const { return Levels.IsEmpty() || !Inside(X, Y) ? 0.f : Levels[Y * SizeX + X] * Rise; }
	float LowAt(int32 X, int32 Y) const { return HeightAt(X, Y) - (IsStep(X, Y) ? Rise * 0.25f : 0.f); }
	/** The way a stair cell climbs; nought where there is no stair. */
	FIntPoint Climb(int32 X, int32 Y) const { return Climbs.IsEmpty() || !Inside(X, Y) ? FIntPoint::ZeroValue : Climbs[Y * SizeX + X]; }
	bool IsStep(int32 X, int32 Y) const { return Climb(X, Y) != FIntPoint::ZeroValue; }
	/** On a stair, beside one, or under a gallery: nothing is set down here. */
	bool IsKeptClear(int32 X, int32 Y) const;
	TArray<FAshenGallery> Galleries;
	int32 Stairways = 0;

	EAshenCell Get(int32 X, int32 Y) const
	{
		return (X < 0 || Y < 0 || X >= SizeX || Y >= SizeY) ? EAshenCell::Wall : Cells[Y * SizeX + X];
	}

private:
	static bool Inside(int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < SizeX && Y < SizeY; }
	int32 TryLevels(FRandomStream& Random, TArray<float>& OutLevels, TArray<FIntPoint>& OutClimbs) const;
	TArray<float> Levels;
	TArray<FIntPoint> Climbs;
	void Set(int32 X, int32 Y, EAshenCell Value);
	void Carve(int32 X0, int32 Y0, int32 X1, int32 Y1);
	void Corridor(const FAshenRoom& A, const FAshenRoom& B, bool bAcrossFirst);
	bool StairsReachable() const;
};
