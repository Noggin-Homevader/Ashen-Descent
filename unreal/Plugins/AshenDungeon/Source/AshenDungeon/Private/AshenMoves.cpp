#include "AshenMoves.h"

/*
 * Guards, cuts and grips, after the way the weapons are handled:
 *  - longsword: the hands at the hips with the point at the face (Pflug); the falling cut from the shoulder (vom Tag,
 *    Oberhau), the rising cut (Unterhau) and the flat cut with the hilt high (Zwerchhau);
 *  - sword and shield: the shield forward, covering the sword arm as it strikes;
 *  - long axe: both hands far apart on the haft in guard, sliding together as the blow falls;
 *  - spear: the back hand at the hip drives, the front hand guides;
 *  - daggers: close in, one thrust after the other, then both across.
 */
namespace
{
	/** A moment of a one- or two-handed cut: the leading hand, where the weapon points, the chest and the grip. */
	struct FCutKey
	{
		float Time;
		FVector At;
		FVector Haft;
		float Twist;
		/** How far the second hand is down the haft from the first. */
		float Apart;
	};

	/** Turns one direction toward another by a share of the angle between them. */
	FVector Swung(const FVector& From, const FVector& To, float Share)
	{
		const FQuat Whole = FQuat::FindBetweenNormals(From, To);
		return FQuat::Slerp(FQuat::Identity, Whole, Share).RotateVector(From);
	}

	/** The way the weapon stands ready. */
	FCutKey Ready(EAshenHold Hold)
	{
		switch (Hold)
		{
		case EAshenHold::SwordShield: return { 0.f, FVector(18, 27, -45), FVector(0.74, 0.12, 0.66).GetSafeNormal(), 0.f, 0.f };
		case EAshenHold::TwoSword: return { 0.f, FVector(26, 7, -42), FVector(0.78, -0.08, 0.62), 0.f, 11.f };
		case EAshenHold::TwoAxe: return { 0.f, FVector(24, 10, -34), FVector(0.4, 0.36, 0.84), 0.f, 36.f };
		case EAshenHold::Scythe: return { 0.f, FVector(22, 14, -32), FVector(0.55, 0.25, 0.8), 0.f, 34.f };
		case EAshenHold::Spear: return { 0.f, FVector(2, 18, -46), FVector(0.94, -0.16, 0.3), 0.f, -32.f };
		case EAshenHold::Daggers: return { 0.f, FVector(26, 19, -30), FVector(0.85, -0.05, 0.52), 0.f, 0.f };
		case EAshenHold::Staff: return { 0.f, FVector(20, 26, -28), FVector(0.06, 0.04, 1.0).GetSafeNormal(), 0.f, 0.f };
		case EAshenHold::Wand: return { 0.f, FVector(20, 24, -38), FVector(0.3, 0.05, 0.95).GetSafeNormal(), 0.f, 0.f };
		case EAshenHold::Crossbow: return { 0.f, FVector(18, 13, -34), FVector(0.93, -0.12, 0.2).GetSafeNormal(), 0.f, -24.f };
		default: return { 0.f, FVector(22, 22, -46), FVector(0.85, 0.02, 0.52), 0.f, 0.f };
		}
	}

	/** Wind up, land and follow through, for each blow of each way of holding. */
	void Cut(EAshenHold Hold, int32 Step, TArray<FCutKey>& Keys)
	{
		auto Three = [&Keys](FVector A, FVector Ha, float Ta, float Da, FVector B, FVector Hb, float Tb, float Db, FVector C, FVector Hc, float Tc, float Dc)
		{
			Keys.Add({ 0.17f, A, Ha.GetSafeNormal(), Ta, Da });
			Keys.Add({ 0.30f, B, Hb.GetSafeNormal(), Tb, Db });
			Keys.Add({ 0.43f, C, Hc.GetSafeNormal(), Tc, Dc });
		};
		switch (Hold)
		{
		case EAshenHold::OneHand:
		case EAshenHold::SwordShield:
			if (Step % 3 == 0)		// Falling cut from the shoulder.
				Three({ -2, 30, 12 }, { -0.6, 0.25, 0.75 }, 26, 0, { 46, 6, -14 }, { 0.95, -0.28, 0.05 }, -6, 0, { 22, -16, -46 }, { 0.4, -0.62, -0.66 }, -24, 0);
			else if (Step % 3 == 1)	// Rising cut back from the far hip.
				Three({ 18, -18, -44 }, { 0.1, -0.75, -0.6 }, -26, 0, { 46, 8, -20 }, { 0.95, 0.25, 0.15 }, 4, 0, { 22, 34, 6 }, { 0.1, 0.7, 0.7 }, 26, 0);
			else					// Overhead.
				Three({ -2, 16, 24 }, { -0.75, 0.0, 0.66 }, 14, 0, { 48, 8, -4 }, { 1.0, -0.05, 0.05 }, -4, 0, { 36, 4, -42 }, { 0.65, -0.1, -0.75 }, -10, 0);
			break;
		case EAshenHold::TwoSword:
			if (Step % 3 == 0)		// Oberhau from vom Tag.
				Three({ 10, 20, 4 }, { -0.45, 0.25, 0.86 }, 24, 11, { 44, 4, -16 }, { 0.9, -0.34, 0.1 }, -6, 11, { 26, -8, -46 }, { 0.5, -0.55, -0.65 }, -22, 11);
			else if (Step % 3 == 1)	// Unterhau.
				Three({ 22, -8, -46 }, { 0.2, -0.72, -0.66 }, -24, 11, { 44, 6, -22 }, { 0.95, 0.2, 0.2 }, 4, 11, { 24, 16, 8 }, { 0.1, 0.55, 0.83 }, 24, 11);
			else					// Zwerchhau, hilt high.
				Three({ 16, 16, 14 }, { -0.5, 0.86, 0.1 }, 24, 11, { 38, 2, 10 }, { 1.0, 0.05, 0.0 }, 0, 11, { 24, -12, 8 }, { -0.1, -0.99, 0.0 }, -26, 11);
			break;
		case EAshenHold::TwoAxe:
			if (Step % 3 == 0)		// Down across from the shoulder, the hands sliding together.
				Three({ 8, 22, 8 }, { -0.65, 0.36, 0.67 }, 30, 34, { 40, 4, -24 }, { 0.9, -0.22, -0.08 }, -8, 26, { 26, -10, -48 }, { 0.45, -0.5, -0.74 }, -28, 24);
			else if (Step % 3 == 1)	// Flat from the far side.
				Three({ 18, -14, -16 }, { -0.35, -0.92, 0.15 }, -32, 28, { 40, 4, -20 }, { 1.0, 0.0, 0.0 }, 4, 26, { 22, 22, -18 }, { -0.2, 0.97, 0.1 }, 30, 28);
			else					// Overhead chop.
				Three({ -2, 6, 28 }, { -0.85, 0.0, 0.52 }, 8, 30, { 42, 5, -10 }, { 0.96, -0.05, 0.1 }, 0, 26, { 30, 5, -50 }, { 0.6, 0.0, -0.8 }, 0, 24);
			break;
		case EAshenHold::Scythe:
			if (Step % 2 == 0)		// The long sweep, right to left.
				Three({ 8, 28, -28 }, { 0.05, 0.99, 0.1 }, 34, 32, { 32, 6, -34 }, { 0.98, 0.1, -0.15 }, -4, 30, { 20, -10, -32 }, { 0.1, -0.99, 0.0 }, -34, 28);
			else					// And back.
				Three({ 20, -10, -30 }, { 0.0, -0.99, 0.1 }, -32, 28, { 32, 6, -34 }, { 0.98, -0.1, -0.15 }, 4, 30, { 10, 28, -28 }, { 0.1, 0.99, 0.05 }, 32, 32);
			break;
		case EAshenHold::Spear:
			if (Step % 3 == 2)		// A long thrust from high.
				Three({ -8, 20, -4 }, { 0.95, -0.12, -0.2 }, 26, -34, { 38, 8, -12 }, { 0.98, -0.1, -0.12 }, -10, -20, { 32, 8, -18 }, { 0.98, -0.1, -0.1 }, -6, -24);
			else
				Three({ -12, 20, -44 }, { 0.98, -0.14, 0.12 }, 20, -34, { 30, 10, -30 }, { 0.99, -0.1, 0.06 }, -12, -18, { 20, 12, -34 }, { 0.98, -0.12, 0.1 }, -6, -24);
			break;
		case EAshenHold::Daggers:
			// The keys are for the right hand; the left is made from them below.
			if (Step % 3 == 2)
				Three({ 14, 30, 4 }, { 0.3, 0.42, 0.86 }, 0, 0, { 38, 3, -20 }, { 0.92, -0.38, 0.0 }, 0, 0, { 24, -14, -40 }, { 0.5, -0.65, -0.55 }, 0, 0);
			else
				Three({ 6, 24, -24 }, { 1.0, 0.0, 0.2 }, 18, 0, { 50, 7, -16 }, { 1.0, -0.1, 0.0 }, -16, 0, { 36, 12, -24 }, { 0.98, -0.05, 0.15 }, -8, 0);
			break;
		case EAshenHold::Staff:
			// Drawn back upright, then thrown forward at what is aimed at.
			Three({ 8, 26, -20 }, { -0.2, 0.1, 0.97 }, 18, 0, { 42, 14, -14 }, { 0.82, -0.05, 0.57 }, -10, 0, { 32, 18, -24 }, { 0.6, 0.0, 0.8 }, -4, 0);
			break;
		case EAshenHold::Crossbow:
			// Raised to the shoulder, kicked back by the shot, and lowered.
			Three({ 12, 13, -8 }, { 1.0, -0.08, 0.02 }, 12, -26, { 13, 13, -6 }, { 1.0, -0.06, 0.03 }, 12, -26, { 7, 14, -5 }, { 0.97, -0.06, 0.2 }, 14, -26);
			break;
		case EAshenHold::Bow:
			break;
		case EAshenHold::Wand:
			Three({ 6, 30, -6 }, { -0.2, 0.15, 0.97 }, 18, 0, { 48, 12, -10 }, { 0.98, -0.08, 0.15 }, -10, 0, { 34, 18, -24 }, { 0.85, 0.0, 0.52 }, -4, 0);
			break;
		}
	}

	FCutKey Between(const FCutKey& A, const FCutKey& B, float Share)
	{
		return { 0.f, FMath::Lerp(A.At, B.At, Share), Swung(A.Haft, B.Haft, Share), FMath::Lerp(A.Twist, B.Twist, Share), FMath::Lerp(A.Apart, B.Apart, Share) };
	}

	bool IsTwoHanded(EAshenHold Hold)
	{
		return Hold == EAshenHold::Crossbow || Hold == EAshenHold::TwoSword || Hold == EAshenHold::TwoAxe || Hold == EAshenHold::Scythe || Hold == EAshenHold::Spear;
	}

	FAshenHandPose Hand(const FVector& At, const FVector& Haft, const FVector& Edge)
	{
		FAshenHandPose Pose;
		Pose.bUse = true;
		Pose.At = At;
		Pose.Haft = Haft.GetSafeNormal();
		Pose.Edge = Edge.GetSafeNormal();
		Pose.Thumb = Pose.Haft;
		return Pose;
	}

	/** The shield on the left arm, its face to the front and the thumb up. */
	FAshenHandPose Shield(const FVector& At)
	{
		FAshenHandPose Pose = Hand(At, FVector(1.0, -0.16, 0.0), FVector(0.0, 0.0, 1.0));
		Pose.Thumb = FVector(0.0, 0.2, 1.0).GetSafeNormal();
		return Pose;
	}

	/** The bow in the left hand, its string to the archer. */
	FAshenHandPose BowHand(const FVector& At, const FVector& Up)
	{
		FAshenHandPose Pose = Hand(At, Up, FVector(0.0, 1.0, 0.0));
		return Pose;
	}

	/** Drawing and loosing: the bow goes out ahead, the string comes back to the cheek, and the hand flies open. */
	FAshenArms Archer(EAshenMove Move, float Time)
	{
		FAshenArms Out;

		const FVector LowBow(20, -24, -47), OutBow(52, -12, -3), Cheek(2, 12, 6), Nock(38, -8, -4);
		const FVector LowUp = FVector(0.35, 0.16, 0.92).GetSafeNormal(), OutUp = FVector(0.02, 0.12, 0.99).GetSafeNormal();
		if (Move != EAshenMove::Swing)
		{
			Out.Left = BowHand(LowBow, LowUp);
			if (Move == EAshenMove::Block)
			{
				Out.Left = BowHand(FVector(32, -4, -10), FVector(0.1, 0.75, 0.65).GetSafeNormal());
			}
			return Out;
		}
		const float Raise = FMath::SmoothStep(0.f, 0.13f, Time) * (1.f - FMath::SmoothStep(0.44f, 0.6f, Time));
		Out.Left = BowHand(FMath::Lerp(LowBow, OutBow, Raise), Swung(LowUp, OutUp, Raise));
		Out.Twist = 48.f * Raise;
		// The nocking hand: to the string, back with it, then away.
		const float Drawn = FMath::SmoothStep(0.12f, 0.27f, Time);
		FVector At = FMath::Lerp(Nock, Cheek, Drawn);
		if (Time > 0.3f)
		{
			At = FMath::Lerp(At, FVector(-10, 24, 0), FMath::SmoothStep(0.3f, 0.36f, Time));
		}
		Out.Right = Hand(At, FVector(0.0, 0.2, 1.0), FVector(1.0, 0.0, 0.0));
		Out.Right.bUse = Time > 0.03f && Time < 0.5f;
		return Out;
	}

	FVector Mirrored(const FVector& V)
	{
		return FVector(V.X, -V.Y, V.Z);
	}

	/** Both arms for a moment of the leading hand. */
	FAshenArms Arms(EAshenHold Hold, const FCutKey& Key, const FVector& Edge)
	{
		FAshenArms Out;
		Out.Twist = Key.Twist;
		Out.Right = Hand(Key.At, Key.Haft, Edge);
		if (Hold == EAshenHold::SwordShield)
		{
			Out.Left = Shield(FVector(33, -6, -15));
		}
		else if (IsTwoHanded(Hold))
		{
			// A negative distance puts the second hand forward of the first, as on a spear.
			Out.Left = Hand(Key.At - Key.Haft * Key.Apart, Key.Haft, Edge);
		}
		return Out;
	}
}

FAshenArms AshenMoves::Sample(EAshenHold Hold, EAshenMove Move, int32 Step, float Time, int32 After)
{
	const FCutKey Guard = Ready(Hold);
	// A wand hangs from the walking arm; everything else has its own guard.
	const bool bCaster = Hold == EAshenHold::Wand;
	const FVector Down(0.45, 0.0, -0.9);
	FAshenArms Out;
	if (Move == EAshenMove::Work)
	{
		struct FWork { float Time; FVector At, Haft, Edge; float Apart, Twist, Drive; };
		static const FWork Chop[] = { { 0.f, FVector(20, 22, -8), FVector(-0.25, 0.75, 0.62), FVector(0.9, 0.2, 0.2), 24, 26, -0.4f }, { 0.42f, FVector(6, 32, 4), FVector(-0.6, 0.5, 0.62), FVector(0.6, 0.7, 0.1), 24, 38, -0.6f }, { 0.60f, FVector(40, -2, -16), FVector(0.86, -0.48, 0.05), FVector(-0.45, -0.88, 0.0), 26, -14, 0.8f }, { 0.76f, FVector(39, -4, -17), FVector(0.84, -0.52, 0.03), FVector(-0.45, -0.88, 0.0), 26, -15, 0.7f }, { 1.f, FVector(20, 22, -8), FVector(-0.25, 0.75, 0.62), FVector(0.9, 0.2, 0.2), 24, 26, -0.4f } };
		static const FWork Pick[] = { { 0.f, FVector(24, 8, 0), FVector(0.2, 0.1, 0.97), FVector(0.97, 0, -0.2), 28, 6, -0.1f }, { 0.40f, FVector(4, 10, 30), FVector(-0.72, 0.1, 0.68), FVector(0.68, 0, 0.72), 28, 12, -0.6f }, { 0.60f, FVector(44, 2, -20), FVector(0.92, 0, -0.36), FVector(-0.36, 0, -0.92), 30, -4, 0.9f }, { 0.78f, FVector(43, 2, -21), FVector(0.90, 0, -0.38), FVector(-0.38, 0, -0.90), 30, -4, 0.8f }, { 1.f, FVector(24, 8, 0), FVector(0.2, 0.1, 0.97), FVector(0.97, 0, -0.2), 28, 6, -0.1f } };
		static const FWork Reap[] = { { 0.f, FVector(38, 14, -44), FVector(0.5, 0.3, 0.6), FVector(0.4, -0.9, 0), 0, 8, 0.5f }, { 0.35f, FVector(34, 24, -44), FVector(0.4, 0.6, 0.55), FVector(0.4, -0.9, 0), 0, 16, 0.5f }, { 0.60f, FVector(42, 0, -48), FVector(0.7, -0.3, 0.4), FVector(0.2, -0.95, 0), 0, -8, 0.7f }, { 1.f, FVector(38, 14, -44), FVector(0.5, 0.3, 0.6), FVector(0.4, -0.9, 0), 0, 8, 0.5f } };
		static const FWork Cast[] = { { 0.f, FVector(26, 10, -28), FVector(0.72, 0, 0.7), FVector(0.7, 0, -0.72), 26, 0, 0.f }, { 0.42f, FVector(-2, 18, 10), FVector(-0.86, 0.1, 0.5), FVector(0.5, 0, 0.86), 26, 18, -0.6f }, { 0.66f, FVector(44, 6, -6), FVector(0.97, 0, 0.22), FVector(0.22, 0, -0.97), 26, -6, 0.8f }, { 1.f, FVector(26, 10, -28), FVector(0.72, 0, 0.7), FVector(0.7, 0, -0.72), 26, 0, 0.f } };
		const FWork* Row = Step == 0 ? Chop : Step == 1 ? Pick : Step == 2 ? Reap : Cast;
		const int32 Many = Step == 2 || Step == 3 ? 4 : 5;
		FWork Now = Cast[0];
		if (Step <= 3)
		{
			const float Round = Step == 3 ? FMath::Min(Time, 1.f) : FMath::Frac(Time / (Step == 2 ? 0.9f : 1.05f));
			int32 Next = 1;
			while (Next < Many - 1 && Round > Row[Next].Time)
			{
				++Next;
			}
			const FWork& A = Row[Next - 1];
			const FWork& B = Row[Next];
			const float U = FMath::Clamp((Round - A.Time) / FMath::Max(B.Time - A.Time, 0.01f), 0.f, 1.f);
			// Quickest as it lands.
			const float Share = Step < 2 && Next == 2 ? U * U : FMath::SmoothStep(0.f, 1.f, U);
			Now = { Round, FMath::Lerp(A.At, B.At, Share), Swung(A.Haft.GetSafeNormal(), B.Haft.GetSafeNormal(), Share), FMath::Lerp(A.Edge, B.Edge, Share).GetSafeNormal(), FMath::Lerp(A.Apart, B.Apart, Share), FMath::Lerp(A.Twist, B.Twist, Share), FMath::Lerp(A.Drive, B.Drive, Share) };
		}
		else if (Step == 4)
		{
			Now.At.Z += FMath::Sin(Time * 1.6f) * 0.7f;
		}
		else if (Step == 5)
		{
			Now.At += FVector(2.0, 0.0, FMath::Sin(Time * 22.f) * 0.8f);
			Now.Haft = FVector(0.82, 0.0, 0.57);
		}
		else if (Step == 6)
		{
			// Leaning back against it, and the free hand winding.
			Now.At = FVector(18, 8, -16 + FMath::Sin(Time * 5.5f) * 1.6f);
			Now.Haft = FVector(0.42, 0.0, 0.91);
			Now.Edge = FVector(0.91, 0.0, -0.42);
			Now.Drive = -0.55f;
		}
		else
		{
			Now.At = FVector(36 + FMath::Cos(Time * 4.f) * 7, 8 + FMath::Sin(Time * 4.f) * 7, -20);
			Now.Haft = FVector(0.1, 0.0, -1.0);
			Now.Edge = FVector(1.0, 0.0, 0.0);
			Now.Apart = 0.f;
		}
		Out.Right = Hand(Now.At, Now.Haft.GetSafeNormal(), Now.Edge.GetSafeNormal());
		if (Now.Apart > 0.f)
		{
			FVector Other = Now.At - Now.Haft.GetSafeNormal() * Now.Apart;
			if (Step == 6)
			{
				Other = Now.At + FVector(6.0 + FMath::Cos(Time * 11.f) * 4.0, -9.0, 4.0 + FMath::Sin(Time * 11.f) * 4.0);
			}
			Out.Left = Hand(Other, Now.Haft.GetSafeNormal(), Now.Edge.GetSafeNormal());
		}
		Out.Twist = Now.Twist;
		Out.Drive = Now.Drive;
		return Out;
	}

	if (Move == EAshenMove::None)
	{
		return Out;
	}

	if (Move == EAshenMove::Stow)
	{
		// Out to the hilt and back again.
		const float Reach = FMath::Sin(UE_PI * FMath::Clamp(Time / StowTime, 0.f, 1.f));
		const bool bBack = Step == 1;
		const FVector Side(12, 26, -48), There = bBack ? FVector(-2, 22, 13) : FVector(16, -13, -46);
		Out.Right = Hand(FMath::Lerp(Side, There, Reach), bBack ? FVector(-0.2, 0.35, 0.9) : FVector(0.55, 0.0, 0.8), Down);
		Out.Twist = (bBack ? 8.f : -14.f) * Reach;
		return Out;
	}
	if (Hold == EAshenHold::Bow && Move != EAshenMove::Drink)
	{
		return Archer(Move, Time);
	}

	if (Move == EAshenMove::Block)
	{
		switch (Hold)
		{
		case EAshenHold::SwordShield:
			Out = Arms(Hold, Guard, Down);
			Out.Left = Shield(FVector(34, 1, -8));
			break;
		case EAshenHold::OneHand:
		case EAshenHold::TwoSword:
			// The blade across the body, hilt out to the side.
			Out = Arms(Hold, { 0.f, FVector(30, 20, -8), FVector(0.22, -0.82, 0.52).GetSafeNormal(), -10.f, 13.f }, FVector(1.0, 0.0, 0.3));
			break;
		case EAshenHold::Daggers:
			Out.Right = Hand(FVector(30, 7, -10), FVector(0.25, -0.6, 0.76), FVector(1, 0, 0));
			Out.Left = Hand(FVector(30, -7, -14), FVector(0.25, 0.6, 0.76), FVector(1, 0, 0));
			break;
		case EAshenHold::Staff:
		case EAshenHold::Wand:
			Out = Arms(Hold, { 0.f, FVector(32, 8, -12), FVector(0.1, -0.7, 0.7).GetSafeNormal(), 0.f, 0.f }, FVector(1, 0, 0));
			break;
		default:
			// The haft level across the chest, hands wide.
			Out = Arms(Hold, { 0.f, FVector(32, 18, -14), FVector(0.05, 0.99, 0.08).GetSafeNormal(), 0.f, 36.f }, FVector(1, 0, 0));
			break;
		}
		return Out;
	}

	if (Move == EAshenMove::Swing)
	{
		TArray<FCutKey> Keys;
		Keys.Add(Guard);
		if (After != INDEX_NONE)
		{
			// One blow out of another: from where the last left the weapon, with no going back to the guard between.
			TArray<FCutKey> Last;
			Cut(Hold, After, Last);
			if (!Last.IsEmpty() && Hold != EAshenHold::Daggers)
			{
				Keys[0] = Last.Last();
				Keys[0].Time = 0.f;
			}
		}
		Cut(Hold, Step, Keys);
		FCutKey Rest = Guard;
		Rest.Time = 0.6f;
		Keys.Add(Rest);
		// One unbroken curve through the guard, the wind up, the landing and the follow through: it hangs a moment
		// at the top, is quickest as it lands, and does not stop there.
		const auto Along = [&Keys](float When)
		{
			int32 Next = 1;
			while (Next < Keys.Num() - 1 && When > Keys[Next].Time)
			{
				++Next;
			}
			const int32 A = Next - 1, B = Next;
			const float Span = Keys[B].Time - Keys[A].Time;
			const float U = FMath::Clamp((When - Keys[A].Time) / Span, 0.f, 1.f);
			// How much of its neighbours' speed each moment keeps.
			static const float Carry[] = { 0.f, 0.16f, 1.f, 0.5f, 0.f };
			const auto Slope = [&Keys](int32 At, auto Value)
			{
				if (At == 0 || At == Keys.Num() - 1)
				{
					return (Value(Keys[At]) - Value(Keys[At])) * 0.f;
				}
				return (Value(Keys[At + 1]) - Value(Keys[At - 1])) * (Carry[FMath::Min(At, 4)] / (Keys[At + 1].Time - Keys[At - 1].Time));
			};
			const float U2 = U * U, U3 = U2 * U;
			const auto Curve = [&](auto Value)
			{
				return Value(Keys[A]) * (2.f * U3 - 3.f * U2 + 1.f) + Slope(A, Value) * ((U3 - 2.f * U2 + U) * Span) + Value(Keys[B]) * (-2.f * U3 + 3.f * U2) + Slope(B, Value) * ((U3 - U2) * Span);
			};
			FCutKey Now = Between(Keys[A], Keys[B], U2 * (3.f - 2.f * U));
			// The haft is turned, not slid, so it takes its share of the angle from how far the hand has gone.
			Now.At = Curve([](const FCutKey& Key) { return Key.At; });
			Now.Twist = Curve([](const FCutKey& Key) { return Key.Twist; });
			Now.Apart = Curve([](const FCutKey& Key) { return Key.Apart; });
			const FVector Bent = Curve([](const FCutKey& Key) { return Key.Haft; });
			if (FVector::DotProduct(Keys[A].Haft, Keys[B].Haft) > -0.35)
			{
				Now.Haft = Bent.GetSafeNormal(UE_SMALL_NUMBER, Now.Haft);
			}
			return Now;
		};
		const FCutKey Now = Along(Time);
		// The edge leads: it looks the way the far end of the weapon is travelling.
		const auto Point = [](const FCutKey& Key) { return Key.At + Key.Haft * 60.0; };
		const FVector Travel = Point(Along(FMath::Min(Time + 0.03f, 0.599f))) - Point(Along(FMath::Max(Time - 0.03f, 0.f)));
		const FVector Edge = Travel.IsNearlyZero(2.0) ? Down : Travel.GetSafeNormal();
		Out = Arms(Hold, Now, FMath::Lerp(Down, Edge, FMath::Clamp(FMath::Min(Time, 0.6f - Time) / 0.12f, 0.f, 1.f)));
		// The body is behind it: back over the rear foot, then through onto the front one, and home.
		const auto Bump = [Time](float From, float Top, float To) { return Time <= From || Time >= To ? 0.f : FMath::SmoothStep(0.f, 1.f, Time < Top ? (Time - From) / (Top - From) : (To - Time) / (To - Top)); };
		const float Heft = Hold == EAshenHold::TwoAxe || Hold == EAshenHold::Scythe ? 1.35f : Hold == EAshenHold::TwoSword || Hold == EAshenHold::Spear ? 1.15f : bCaster || Hold == EAshenHold::Crossbow ? 0.45f : 1.f;
		Out.Drive = (Bump(0.16f, 0.32f, 0.62f) - 0.5f * Bump(0.f, 0.16f, 0.3f)) * Heft;
		if (Hold == EAshenHold::Daggers)
		{
			const FAshenHandPose Waiting = Hand(Mirrored(Guard.At), Mirrored(Guard.Haft), Down);
			const FAshenHandPose Struck = Hand(Mirrored(Now.At), Mirrored(Now.Haft), Mirrored(Edge));
			if (Step % 3 == 2)
			{
				Out.Left = Struck;
				Out.Left.At.Z -= 4.0;
			}
			else if (Step % 3 == 1)
			{
				// The second thrust is the left hand's.
				Out.Left = Struck;
				Out.Right = Hand(Guard.At, Guard.Haft, Down);
				Out.Twist = -Out.Twist;
			}
			else
			{
				Out.Left = Waiting;
			}
		}
		return Out;
	}

	// Standing or walking with the weapon ready: a staff upright in one hand, a shield held up with the sword low behind it.
	if (!bCaster)
	{
		Out = Arms(Hold, Guard, Down);
		if (Hold == EAshenHold::Daggers)
		{
			Out.Left = Hand(Mirrored(Guard.At) + FVector(4, 0, 6), Mirrored(Guard.Haft), Down);
		}
	}

	if (Move == EAshenMove::Drink)
	{
		// The free hand brings the flask up, holds it to the mouth with the head tipped back, and lowers it.
		struct FSip { float Time; FVector At; FVector Neck; float Back; };
		const FSip Sips[] = {
			{ 0.f, FVector(12, -24, -46), FVector(0.0, 0.0, 1.0), 0.f },
			{ 0.22f, FVector(26, -14, -16), FVector(-0.1, 0.1, 1.0), 0.f },
			{ 0.42f, FVector(21, -5, 13), FVector(-0.75, 0.15, 0.3), 10.f },
			{ 0.84f, FVector(20, -5, 17), FVector(-0.85, 0.15, -0.45), 24.f },
			{ DrinkTime, FVector(12, -24, -46), FVector(0.0, 0.0, 1.0), 0.f } };
		int32 Next = 1;
		while (Next < UE_ARRAY_COUNT(Sips) - 1 && Time > Sips[Next].Time)
		{
			++Next;
		}
		const FSip& A = Sips[Next - 1];
		const FSip& B = Sips[Next];
		const float Share = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Time - A.Time) / (B.Time - A.Time), 0.f, 1.f));
		const FVector Neck = Swung(A.Neck.GetSafeNormal(), B.Neck.GetSafeNormal(), Share);
		Out.Left = Hand(FMath::Lerp(A.At, B.At, Share), Neck, FVector(0.0, 1.0, 0.0));
		Out.HeadBack = FMath::Lerp(A.Back, B.Back, Share);
		// The weapon hand drops to the side out of the way; a staff stays standing.
		if (Hold != EAshenHold::Staff)
		{
			Out.Right = Hand(FVector(14, 26, -46), FVector(0.85, 0.1, -0.2), Down);
			Out.Right.bUse = !bCaster;
		}
		Out.Twist = 0.f;
	}
	return Out;
}
