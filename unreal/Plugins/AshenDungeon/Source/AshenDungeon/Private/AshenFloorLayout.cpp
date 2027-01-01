#include "AshenFloorLayout.h"

#include "Math/RandomStream.h"

void FAshenFloorLayout::Set(int32 X, int32 Y, EAshenCell Value)
{
	// A two-cell border always stays solid.
	if (X > 1 && Y > 1 && X < SizeX - 2 && Y < SizeY - 2)
	{
		Cells[Y * SizeX + X] = Value;
	}
}

void FAshenFloorLayout::Carve(int32 X0, int32 Y0, int32 X1, int32 Y1)
{
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			Set(X, Y, EAshenCell::Floor);
		}
	}
}

void FAshenFloorLayout::Corridor(const FAshenRoom& A, const FAshenRoom& B, bool bAcrossFirst)
{
	const int32 AX = A.CenterX(), AY = A.CenterY(), BX = B.CenterX(), BY = B.CenterY();
	const int32 BendX = bAcrossFirst ? BX : AX;
	const int32 BendY = bAcrossFirst ? AY : BY;

	// Three cells wide: across, then along (or the other way round).
	Carve(FMath::Min(AX, BX), BendY - 1, FMath::Max(AX, BX), BendY + 1);
	Carve(BendX - 1, FMath::Min(AY, BY), BendX + 1, FMath::Max(AY, BY));
}

void FAshenFloorLayout::Generate(int32 Seed, bool bGuardian)
{
	FRandomStream Random(Seed);
	Levels.Reset();
	Climbs.Reset();
	Galleries.Reset();
	Stairways = 0;

	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		Cells.Init(EAshenCell::Wall, SizeX * SizeY);
		Rooms.Reset();

		// Entrance, four fighting rooms zigzagging left and right, then the boss room.
		const int32 MiddleRooms = bGuardian ? 1 : 4;
		Rooms.Add({ SizeX / 2 - 5, 3, 10, 8 });
		const bool bLeftFirst = Random.FRand() < 0.5f;
		for (int32 Index = 0; Index < MiddleRooms; ++Index)
		{
			const bool bLeft = (Index % 2 == 0) == bLeftFirst;
			const int32 Width = Random.RandRange(11, 13);
			const int32 Length = Random.RandRange(9, 10);
			const int32 X0 = (bLeft ? 3 : SizeX - 3 - Width) + Random.RandRange(0, 2) * (bLeft ? 1 : -1);
			Rooms.Add({ X0, 13 + Index * 10, Width, Length });
		}
		if (bGuardian)
		{
			Rooms.Add({ SizeX / 2 - 11, 26, 22, 22 });
		}
		else
		{
			Rooms.Add({ SizeX / 2 - 8, SizeY - 19, 16, 16 });
		}

		for (int32 Index = 0; Index < Rooms.Num(); ++Index)
		{
			const FAshenRoom& Room = Rooms[Index];
			// Some are round and some have their corners cut, as in Ashen Descent.
			const float Shape = Index == 0 || Index == Rooms.Num() - 1 ? 1.f : Random.FRand();
			for (int32 Y = 0; Y < Room.Length; ++Y)
			{
				for (int32 X = 0; X < Room.Width; ++X)
				{
					const float U = (X + 0.5f) / Room.Width * 2.f - 1.f, V = (Y + 0.5f) / Room.Length * 2.f - 1.f;
					const int32 Corner = FMath::Min(X, Room.Width - 1 - X) + FMath::Min(Y, Room.Length - 1 - Y);
					if (Shape < 0.3f ? U * U + V * V <= 1.12f : Shape < 0.6f ? Corner >= 2 : true)
					{
						Set(Room.X0 + X, Room.Y0 + Y, EAshenCell::Floor);
					}
				}
			}
		}
		for (int32 Index = 0; Index + 1 < Rooms.Num(); ++Index)
		{
			Corridor(Rooms[Index], Rooms[Index + 1], Random.FRand() < 0.5f);
		}

		// Pits and pillars go in the fighting rooms, clear of the three-wide lanes through each centre.
		for (int32 Index = 1; Index <= MiddleRooms; ++Index)
		{
			const FAshenRoom& Room = Rooms[Index];
			const int32 CX = Room.CenterX(), CY = Room.CenterY();
			const int32 PitSideX = Random.FRand() < 0.5f ? -1 : 1;
			const int32 PitSideY = Random.FRand() < 0.5f ? -1 : 1;
			for (int32 DX = 2; DX <= 3; ++DX)
			{
				for (int32 DY = 2; DY <= 3; ++DY)
				{
					Set(CX + DX * PitSideX, CY + DY * PitSideY, EAshenCell::Pit);
				}
			}
			Set(CX - 3 * PitSideX, CY - 2 * PitSideY, EAshenCell::Pillar);
			Set(CX - 3 * PitSideX, CY + 2 * PitSideY, EAshenCell::Pillar);
			Set(CX + 3 * PitSideX, CY - 2 * PitSideY, EAshenCell::Pillar);
		}

		// Four great pillars in the boss room.
		const FAshenRoom& BossRoom = Rooms.Last();
		for (const int32 DX : { -5, 4 })
		{
			for (const int32 DY : { -4, 3 })
			{
				Set(BossRoom.CenterX() + DX, BossRoom.CenterY() + DY, EAshenCell::Pillar);
			}
		}

		Start = FIntPoint(Rooms[0].CenterX(), Rooms[0].CenterY());
		StairsMin = FIntPoint(BossRoom.CenterX() - 1, BossRoom.Y0 + BossRoom.Length - StairSize - 1);
		for (int32 DX = 0; DX < StairSize; ++DX)
		{
			for (int32 DY = 0; DY < StairSize; ++DY)
			{
				Set(StairsMin.X + DX, StairsMin.Y + DY, EAshenCell::Stairs);
			}
		}

		if (StairsReachable())
		{
			return;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("AshenFloorLayout: no connected layout for seed %d"), Seed);
}

void FAshenFloorLayout::Weather(int32 Seed)
{
	const FVector2D Off(Seed % 997 * 0.37, Seed % 613 * 0.71);
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		const TArray<EAshenCell> Was = Cells;
		auto Open = [&Was](int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < SizeX && Y < SizeY && Was[Y * SizeX + X] != EAshenCell::Wall; };
		for (int32 Y = 2; Y < SizeY - 2; ++Y)
		{
			for (int32 X = 2; X < SizeX - 2; ++X)
			{
				if (Was[Y * SizeX + X] != EAshenCell::Wall)
				{
					continue;
				}
				const int32 Beside = Open(X + 1, Y) + Open(X - 1, Y) + Open(X, Y + 1) + Open(X, Y - 1);
				const double Soft = FMath::PerlinNoise2D(Off + FVector2D(X, Y) / 3.3) + 0.35 * FMath::PerlinNoise2D(Off + FVector2D(X, Y) / 1.4);
				if (Beside >= 3 || (Beside > 0 && Pass < 2 && Soft > 0.12))
				{
					Set(X, Y, EAshenCell::Floor);
				}
			}
		}
	}
}

bool FAshenFloorLayout::StairsReachable() const
{
	TArray<FIntPoint> Open{ Start };
	TSet<FIntPoint> Seen{ Start };
	const FIntPoint Steps[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

	while (Open.Num() > 0)
	{
		const FIntPoint Cell = Open.Pop();
		if (Get(Cell.X, Cell.Y) == EAshenCell::Stairs)
		{
			return true;
		}
		for (const FIntPoint& Step : Steps)
		{
			const FIntPoint Next = Cell + Step;
			const EAshenCell Value = Get(Next.X, Next.Y);
			if ((Value == EAshenCell::Floor || Value == EAshenCell::Stairs) && !Seen.Contains(Next))
			{
				Seen.Add(Next);
				Open.Add(Next);
			}
		}
	}
	return false;
}

// ---- two heights

namespace
{
	const FIntPoint FourWays[] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	/** Cells in one stairway. */
	constexpr int32 StairCells = 2;
}

bool FAshenFloorLayout::IsKeptClear(int32 X, int32 Y) const
{
	for (int32 DY = -1; DY <= 1; ++DY)
	{
		for (int32 DX = -1; DX <= 1; ++DX)
		{
			if (IsStep(X + DX, Y + DY))
			{
				return true;
			}
		}
	}
	for (const FAshenGallery& Each : Galleries)
	{
		for (int32 Index = -1; Index <= Each.Last; ++Index)
		{
			if (Each.Cell(Index) == FIntPoint(X, Y))
			{
				return true;
			}
		}
	}
	return false;
}

void FAshenFloorLayout::RaiseLevels(int32 Seed)
{
	// Several tries, and the one with the most stairways; two are plenty.
	FRandomStream Random(Seed * 31 + 7);
	Levels.Reset();
	Climbs.Reset();
	Stairways = 0;
	for (int32 Try = 0; Try < 12 && Stairways < 2; ++Try)
	{
		TArray<float> Heights;
		TArray<FIntPoint> Stairs;
		const int32 Made = TryLevels(Random, Heights, Stairs);
		if (Made > Stairways)
		{
			Stairways = Made;
			Levels = MoveTemp(Heights);
			Climbs = MoveTemp(Stairs);
		}
	}
}

int32 FAshenFloorLayout::TryLevels(FRandomStream& Random, TArray<float>& OutLevels, TArray<FIntPoint>& OutClimbs) const
{
	constexpr int32 Count = SizeX * SizeY;
	auto Open = [this](int32 K) { return Cells[K] != EAshenCell::Wall; };
	auto Beside = [](int32 K, const FIntPoint& Way, int32 Far = 1)
	{
		const int32 X = K % SizeX + Way.X * Far, Y = K / SizeX + Way.Y * Far;
		return K < 0 || !Inside(X, Y) ? INDEX_NONE : Y * SizeX + X;
	};

	// Which room each cell belongs to; rooms that touch count as one.
	TArray<int32> Parent;
	for (int32 Index = 0; Index < Rooms.Num(); ++Index)
	{
		Parent.Add(Index);
	}
	auto Find = [&Parent](int32 A) { while (Parent[A] != A) { A = Parent[A]; } return A; };
	auto Join = [&](int32 A, int32 B) { A = Find(A); B = Find(B); Parent[FMath::Max(A, B)] = FMath::Min(A, B); };
	TArray<int32> Group, Hall;
	Group.Init(INDEX_NONE, Count);
	Hall.Init(INDEX_NONE, Count);
	for (int32 Index = 0; Index < Rooms.Num(); ++Index)
	{
		const FAshenRoom& Room = Rooms[Index];
		for (int32 Y = Room.Y0; Y < Room.Y0 + Room.Length; ++Y)
		{
			for (int32 X = Room.X0; X < Room.X0 + Room.Width; ++X)
			{
				const int32 K = Y * SizeX + X;
				if (!Inside(X, Y) || !Open(K))
				{
					continue;
				}
				if (Group[K] >= 0)
				{
					Join(Group[K], Index);
				}
				else
				{
					Group[K] = Index;
				}
			}
		}
	}
	for (int32 K = 0; K < Count; ++K)
	{
		for (const FIntPoint& Way : FourWays)
		{
			const int32 Other = Beside(K, Way);
			if (Group[K] >= 0 && Other >= 0 && Group[Other] >= 0)
			{
				Join(Group[K], Group[Other]);
			}
		}
	}
	TMap<int32, TArray<int32>> Members;
	for (int32 K = 0; K < Count; ++K)
	{
		if (Group[K] >= 0)
		{
			Group[K] = Find(Group[K]);
			Members.FindOrAdd(Group[K]).Add(K);
		}
	}

	// The corridors: each connected piece of floor outside the rooms, and the rooms it joins.
	TArray<TArray<int32>> Joins;
	for (int32 K0 = 0; K0 < Count; ++K0)
	{
		if (!Open(K0) || Group[K0] >= 0 || Hall[K0] >= 0)
		{
			continue;
		}
		const int32 Mine = Joins.AddDefaulted();
		TArray<int32> Todo = { K0 };
		Hall[K0] = Mine;
		while (!Todo.IsEmpty())
		{
			const int32 K = Todo.Pop();
			for (const FIntPoint& Way : FourWays)
			{
				const int32 Other = Beside(K, Way);
				if (Other < 0 || !Open(Other))
				{
					continue;
				}
				if (Group[Other] >= 0)
				{
					Joins[Mine].AddUnique(Group[Other]);
				}
				else if (Hall[Other] < 0)
				{
					Hall[Other] = Mine;
					Todo.Add(Other);
				}
			}
		}
		Joins[Mine].Sort();
	}

	// Levels go out from the way in; neighbours usually share one.
	TMap<int32, int32> Level;
	TArray<int32> Queue = { Find(0) };
	Level.Add(Queue[0], Random.FRand() < 0.35f ? 1 : 0);
	int32 Flips = 0;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 Here = Queue[Head];
		for (const TArray<int32>& Ends : Joins)
		{
			if (!Ends.Contains(Here))
			{
				continue;
			}
			for (const int32 Next : Ends)
			{
				if (Level.Contains(Next))
				{
					continue;
				}
				const bool bFlip = Flips < 3 && Random.FRand() < 0.42f;
				Flips += bFlip;
				Level.Add(Next, bFlip ? 1 - Level[Here] : Level[Here]);
				Queue.Add(Next);
			}
		}
	}
	for (const TPair<int32, TArray<int32>>& Each : Members)
	{
		if (!Level.Contains(Each.Key))
		{
			Level.Add(Each.Key, 0);
		}
	}

	struct FRun { TArray<int32> Line; FIntPoint Way; int32 First = 0; int32 RoomLevel = 0; int32 HallLevel = 0; };
	TArray<int32> HallLevel;
	HallLevel.Init(0, Joins.Num());

	// Every place a corridor meets a room needs a clean straight stretch: walls on both sides, and a landing at each end.
	auto FindRuns = [&](int32 Corridor_, int32 Room, const TSet<int32>& Used, TArray<FRun>& Out)
	{
		TMap<int32, FIntPoint> Touch;
		for (const int32 K : Members[Room])
		{
			for (const FIntPoint& Way : FourWays)
			{
				const int32 Other = Beside(K, Way);
				if (Other >= 0 && Hall[Other] == Corridor_)
				{
					const FIntPoint* Was = Touch.Find(Other);
					Touch.Add(Other, Was && *Was != Way ? FIntPoint::ZeroValue : Way);
				}
			}
		}
		TArray<int32> Keys;
		Touch.GetKeys(Keys);
		Keys.Sort();
		TSet<int32> Done;
		for (const int32 K0 : Keys)
		{
			if (Done.Contains(K0))
			{
				continue;
			}
			const FIntPoint Way = Touch[K0];
			if (Way == FIntPoint::ZeroValue)
			{
				return false;
			}
			const FIntPoint Side = Way.Y != 0 ? FIntPoint(1, 0) : FIntPoint(0, 1);
			FRun Run;
			Run.Way = Way;
			Run.Line.Add(K0);
			Done.Add(K0);
			for (const int32 Sign : { 1, -1 })
			{
				for (int32 K = Beside(K0, Side * Sign); K >= 0 && Touch.Contains(K) && !Done.Contains(K); K = Beside(K, Side * Sign))
				{
					if (Touch[K] != Way)
					{
						return false;
					}
					Done.Add(K);
					Run.Line.Add(K);
				}
			}
			if (Run.Line.Num() > 6)
			{
				return false;
			}
			Run.Line.Sort();
			const int32 Ends[] = { Beside(Run.Line[0], Side * -1), Beside(Run.Line.Last(), Side) };
			int32 Length = 0;
			for (int32 Step = 0; Step < 14; ++Step)
			{
				bool bGood = true, bFar = false;
				for (const int32 End : Ends)
				{
					const int32 K = Beside(End, Way, Step);
					bGood &= K >= 0 && !Open(K);
				}
				for (const int32 Start_ : Run.Line)
				{
					const int32 K = Beside(Start_, Way, Step);
					if (K < 0 || Hall[K] != Corridor_ || Used.Contains(K))
					{
						bGood = false;
						break;
					}
					for (const FIntPoint& Each : FourWays)
					{
						const int32 Other = Step > 0 ? Beside(K, Each) : INDEX_NONE;
						if (Other >= 0 && Group[Other] >= 0)
						{
							const bool bAhead = Each == Way && Level[Group[Other]] == HallLevel[Corridor_];
							bFar |= bAhead;
							bGood &= bAhead;
						}
					}
				}
				if (!bGood)
				{
					break;
				}
				Length = Step + 1;
				if (bFar)
				{
					break;
				}
			}
			if (Length < StairCells + 2)
			{
				return false;
			}
			Run.First = FMath::Clamp((Length - StairCells) / 2, 1, Length - StairCells - 1);
			Run.RoomLevel = Level[Room];
			Run.HallLevel = HallLevel[Corridor_];
			Out.Add(Run);
		}
		return true;
	};

	// Each corridor takes the level of most of its rooms; a room at the other level gets a stairway, or gives way.
	TMap<int32, int32> Forced;
	TSet<int32> Locked;
	TArray<FRun> Plan;
	bool bSettled = false;
	for (int32 Pass = 0; Pass < 60 && !bSettled; ++Pass)
	{
		for (int32 Index = 0; Index < Joins.Num(); ++Index)
		{
			int32 Up = 0;
			for (const int32 Room : Joins[Index])
			{
				Up += Level[Room];
			}
			const int32 Many = Joins[Index].Num();
			HallLevel[Index] = Forced.Contains(Index) ? Forced[Index] : Many == 0 ? 0 : Up * 2 > Many ? 1 : Up * 2 < Many ? 0 : Level[Joins[Index][0]];
		}
		bool bChanged = false;
		TSet<int32> Used;
		Plan.Reset();
		for (int32 Index = 0; Index < Joins.Num() && !bChanged; ++Index)
		{
			for (const int32 Room : Joins[Index])
			{
				if (Level[Room] == HallLevel[Index])
				{
					continue;
				}
				TArray<FRun> Runs;
				if (!FindRuns(Index, Room, Used, Runs))
				{
					if (!Locked.Contains(Room))
					{
						Level[Room] = HallLevel[Index];
						Locked.Add(Room);
					}
					else if (!Forced.Contains(Index))
					{
						Forced.Add(Index, Level[Room]);
					}
					else
					{
						return 0;
					}
					bChanged = true;
					break;
				}
				for (const FRun& Run : Runs)
				{
					for (int32 Step = 0; Step < Run.First + StairCells + 2; ++Step)
					{
						for (const int32 K : Run.Line)
						{
							Used.Add(Beside(K, Run.Way, Step));
						}
					}
				}
				Plan.Append(Runs);
			}
		}
		bSettled = !bChanged;
	}
	if (!bSettled || Plan.IsEmpty())
	{
		return 0;
	}

	OutLevels.Init(0.f, Count);
	OutClimbs.Init(FIntPoint::ZeroValue, Count);
	for (int32 K = 0; K < Count; ++K)
	{
		if (Open(K))
		{
			OutLevels[K] = Group[K] >= 0 ? Level[Group[K]] : HallLevel[Hall[K]];
		}
	}
	for (const FRun& Run : Plan)
	{
		for (int32 Step = 0; Step < Run.First + StairCells; ++Step)
		{
			for (const int32 Start_ : Run.Line)
			{
				const int32 K = Beside(Start_, Run.Way, Step);
				if (Step < Run.First)
				{
					OutLevels[K] = Run.RoomLevel;
					continue;
				}
				const float Part = (Step - Run.First + 0.5f) / StairCells;
				OutLevels[K] = FMath::Lerp(static_cast<float>(Run.RoomLevel), static_cast<float>(Run.HallLevel), Part);
				OutClimbs[K] = Run.HallLevel > Run.RoomLevel ? Run.Way : Run.Way * -1;
			}
		}
	}

	// No drop without a stair, or the floor stays level.
	for (int32 K = 0; K < Count; ++K)
	{
		for (const FIntPoint& Way : { FIntPoint(1, 0), FIntPoint(0, 1) })
		{
			const int32 Other = Beside(K, Way);
			if (Other < 0 || !Open(K) || !Open(Other))
			{
				continue;
			}
			const bool bA = OutClimbs[K] != FIntPoint::ZeroValue, bB = OutClimbs[Other] != FIntPoint::ZeroValue;
			const float Apart = FMath::Abs(OutLevels[K] - OutLevels[Other]);
			if (!bA && !bB ? Apart > 0.01f : bA && bB ? Apart > 0.51f : Apart > 0.26f)
			{
				UE_LOG(LogTemp, Warning, TEXT("AshenFloorLayout: a drop with no stair; this arrangement is not used"));
				return 0;
			}
		}
	}
	return Plan.Num();
}

void FAshenFloorLayout::PlanGalleries(int32 Seed, float Chance)
{
	Galleries.Reset();
	FRandomStream Random(Seed * 17 + 3);
	for (int32 Index = 1; Index < Rooms.Num(); ++Index)
	{
		const FAshenRoom& Room = Rooms[Index];
		if (Random.FRand() > Chance)
		{
			continue;
		}
		auto In = [&Room](const FIntPoint& C) { return C.X >= Room.X0 && C.Y >= Room.Y0 && C.X < Room.X0 + Room.Width && C.Y < Room.Y0 + Room.Length; };
		TArray<FAshenGallery> Fits;
		for (const FIntPoint& ToWall : FourWays)
		{
			{
				// The pieces are made to climb one way only.
				const FIntPoint Along(ToWall.Y, -ToWall.X);
				// A cell with the wall at its back, room before it, and nothing to do with a stairway or the lanes through the middle.
				auto Good = [&](const FIntPoint& C)
				{
					return In(C) && Get(C.X, C.Y) == EAshenCell::Floor && !IsKeptClear(C.X, C.Y) && Get(C.X + ToWall.X, C.Y + ToWall.Y) == EAshenCell::Wall
						&& Get(C.X - ToWall.X, C.Y - ToWall.Y) == EAshenCell::Floor && FMath::Abs(C.X - Room.CenterX()) + FMath::Abs(C.Y - Room.CenterY()) > 2
						&& FMath::Max(FMath::Abs(C.X - StairsMin.X - 1), FMath::Abs(C.Y - StairsMin.Y - 1)) > 4;
				};
				for (int32 Y = Room.Y0; Y < Room.Y0 + Room.Length; ++Y)
				{
					for (int32 X = Room.X0; X < Room.X0 + Room.Width; ++X)
					{
						const FIntPoint First(X, Y);
						// It begins a step in from the corner, so there is room to come round to it.
						if (!Good(First) || !Good(First - Along) || Good(First - Along * 2))
						{
							continue;
						}
						int32 Long = 0;
						while (Long < 9 && Good(First + Along * Long))
						{
							++Long;
						}
						if (Long >= 6)
						{
							FAshenGallery& One = Fits.AddDefaulted_GetRef();
							One.From = First;
							One.Along = Along;
							One.ToWall = ToWall;
							One.Last = FMath::Min(Long - 1, 8);
							One.Room = Index;
						}
					}
				}
			}
		}
		if (!Fits.IsEmpty())
		{
			Galleries.Add(Fits[Random.RandHelper(Fits.Num())]);
		}
	}
}

void FAshenFloorLayout::Spread(int32 Seed, float Reach, float Islands)
{
	const TArray<EAshenCell> Was = Cells;
	TArray<int32> Away;
	Away.Init(999, SizeX * SizeY);
	TArray<int32> Next;
	for (int32 Index = 0; Index < Was.Num(); ++Index)
	{
		if (Was[Index] != EAshenCell::Wall)
		{
			Away[Index] = 0;
			Next.Add(Index);
		}
	}
	auto Around = [](int32 Index, TFunctionRef<void(int32)> Do)
	{
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 DX = -1; DX <= 1; ++DX)
			{
				if (Inside(Index % SizeX + DX, Index / SizeX + DY))
				{
					Do((Index / SizeX + DY) * SizeX + Index % SizeX + DX);
				}
			}
		}
	};
	for (int32 At = 0; At < Next.Num(); ++At)
	{
		const int32 Here = Next[At];
		Around(Here, [&](int32 To)
		{
			if (Away[To] > Away[Here] + 1)
			{
				Away[To] = Away[Here] + 1;
				Next.Add(To);
			}
		});
	}
	const FVector2D Off(Seed % 881 * 0.41, Seed % 577 * 0.63);
	for (int32 Y = 2; Y < SizeY - 2; ++Y)
	{
		for (int32 X = 2; X < SizeX - 2; ++X)
		{
			const int32 Index = Y * SizeX + X;
			if (Was[Index] != EAshenCell::Wall)
			{
				continue;
			}
			const double Edge = FMath::PerlinNoise2D(Off + FVector2D(X, Y) / 4.7), Isle = FMath::PerlinNoise2D(Off * 1.7 + FVector2D(X, Y) / 3.1);
			if (Away[Index] <= Reach + Edge * 3.2 && !(Away[Index] >= 2 && Isle > 1.0 - Islands))
			{
				Set(X, Y, EAshenCell::Floor);
			}
		}
	}
	// Whatever cannot be walked to closes again.
	TSet<int32> Got = { Start.Y * SizeX + Start.X };
	Next = Got.Array();
	for (int32 At = 0; At < Next.Num(); ++At)
	{
		const int32 Here = Next[At];
		for (const int32 To : { Here - 1, Here + 1, Here - SizeX, Here + SizeX })
		{
			if (Cells.IsValidIndex(To) && Cells[To] != EAshenCell::Wall && Cells[To] != EAshenCell::Pit && Cells[To] != EAshenCell::Pillar && !Got.Contains(To))
			{
				Got.Add(To);
				Next.Add(To);
			}
		}
	}
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		if (Cells[Index] == EAshenCell::Floor && Was[Index] == EAshenCell::Wall && !Got.Contains(Index))
		{
			Cells[Index] = EAshenCell::Wall;
		}
	}
}
