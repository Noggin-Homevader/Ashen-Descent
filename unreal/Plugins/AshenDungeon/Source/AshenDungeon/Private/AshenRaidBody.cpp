#include "AshenRaidBody.h"

#include "AshenCombat.h"
#include "Animation/AnimInstance.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

// Ashen Descent's space: x to the creature's left, y up, z forward.
struct UAshenRaidBody::FBone
{
	const TCHAR* Name;
	FVector A, B;
	int32 Parent;
};

/** A bone's move from its resting place: rows of rotation, then the offset. */
struct UAshenRaidBody::FMove
{
	double R[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
	FVector T = FVector::ZeroVector;

	FVector Turn(const FVector& P) const
	{
		return FVector(R[0] * P.X + R[1] * P.Y + R[2] * P.Z, R[3] * P.X + R[4] * P.Y + R[5] * P.Z, R[6] * P.X + R[7] * P.Y + R[8] * P.Z);
	}
	FVector At(const FVector& P) const { return Turn(P) + T; }
};

namespace
{
	using FBone = UAshenRaidBody::FBone;
	using FMove = UAshenRaidBody::FMove;

#include "AshenRaidBones.inl"

	/** Centimetres to one unit of Ashen Descent's drawing space. */
	constexpr double Units = 100.0 * 0.775 / 0.459;

	FVector Swap(const FVector& V)
	{
		return FVector(V.X, V.Z, V.Y);
	}

	double Ease(double A, double B, double X)
	{
		X = FMath::Clamp((X - A) / (B - A), 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}

	FMove Times(const FMove& A, const FMove& B)
	{
		FMove Out;
		for (int32 Row = 0; Row < 3; ++Row)
		{
			for (int32 Column = 0; Column < 3; ++Column)
			{
				Out.R[Row * 3 + Column] = A.R[Row * 3] * B.R[Column] + A.R[Row * 3 + 1] * B.R[3 + Column] + A.R[Row * 3 + 2] * B.R[6 + Column];
			}
		}
		return Out;
	}

	FMove Of(double A, double B, double C, double D, double E, double F, double G, double H, double I)
	{
		FMove Out;
		const double Values[] = { A, B, C, D, E, F, G, H, I };
		FMemory::Memcpy(Out.R, Values, sizeof(Values));
		return Out;
	}
	FMove RX(double A) { const double C = FMath::Cos(A), S = FMath::Sin(A); return Of(1, 0, 0, 0, C, -S, 0, S, C); }
	FMove RY(double A) { const double C = FMath::Cos(A), S = FMath::Sin(A); return Of(C, 0, S, 0, 1, 0, -S, 0, C); }
	FMove RZ(double A) { const double C = FMath::Cos(A), S = FMath::Sin(A); return Of(C, -S, 0, S, C, 0, 0, 0, 1); }

	/** Turned about a joint, which comes to lie at a place. */
	FMove About(const FMove& Turn, const FVector& Joint, const FVector& At)
	{
		FMove Out = Turn;
		Out.T = At - Turn.Turn(Joint);
		return Out;
	}

	/** Carries the resting length A0-B0 onto A-B by the shortest turn. */
	FMove Along(const FVector& A0, const FVector& B0, const FVector& A, const FVector& B)
	{
		const FVector U = (B0 - A0).GetSafeNormal(), W = (B - A).GetSafeNormal(), V = FVector::CrossProduct(U, W);
		const double C = FVector::DotProduct(U, W);
		FMove Out;
		if (C < -0.9999)
		{
			Out = Of(1, 0, 0, 0, -1, 0, 0, 0, -1);
		}
		else
		{
			const double K = 1.0 / (1.0 + C), X = V.X, Y = V.Y, Z = V.Z;
			Out = Of(1 - K * (Y * Y + Z * Z), -Z + K * X * Y, Y + K * X * Z, Z + K * X * Y, 1 - K * (X * X + Z * Z), -X + K * Y * Z, -Y + K * X * Z, X + K * Y * Z, 1 - K * (X * X + Y * Y));
		}
		Out.T = A - Out.Turn(A0);
		return Out;
	}

	/** The knee of two bones reaching from H to F, pushed toward Bend. */
	FVector Knee(const FVector& H, const FVector& F, double Upper, double Lower, const FVector& Bend, FVector* End = nullptr)
	{
		const FVector D = F - H;
		const double L = FMath::Max(FMath::Abs(Upper - Lower) + 0.01, FMath::Min(D.Size(), Upper + Lower - 0.002));
		const FVector N = D.GetSafeNormal(), M = (Bend - N * FVector::DotProduct(Bend, N)).GetSafeNormal();
		const double X = (Upper * Upper - Lower * Lower + L * L) / (2.0 * L), High = FMath::Sqrt(FMath::Max(0.0, Upper * Upper - X * X));
		if (End)
		{
			*End = H + N * L;
		}
		return H + N * X + M * High;
	}

	/** Where a foot is in its stride: fore and aft from 1 to -1, and how far it is lifted. */
	FVector2D Gait(double Phase, double Planted)
	{
		const double U = FMath::Frac(Phase / UE_DOUBLE_TWO_PI);
		if (U < Planted)
		{
			return FVector2D(1.0 - 2.0 * U / Planted, 0.0);
		}
		const double V = (U - Planted) / (1.0 - Planted);
		return FVector2D(-FMath::Cos(UE_DOUBLE_PI * V), FMath::Sin(UE_DOUBLE_PI * V));
	}

	int32 Find(const TArray<FBone>& Bones, const FString& Name)
	{
		return Bones.IndexOfByPredicate([&Name](const FBone& Each) { return Name == Each.Name; });
	}

	/** From one place to another about a joint, as a limb goes and not straight through itself. */
	FVector About(const FVector& Joint, const FVector& A, const FVector& B, double U)
	{
		const FVector P = A - Joint, Q = B - Joint;
		const FQuat Turn = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(P, Q), U);
		return Joint + Turn.RotateVector(P.GetSafeNormal()) * FMath::Lerp(P.Size(), Q.Size(), U);
	}

	/** A blow in three parts: drawn back, through, and home again. */
	struct FBeat
	{
		double Wind, Hit, Home, Weight;
		FBeat(double A) : Wind(Ease(0, .40, A)), Hit(Ease(.40, .56, A)), Home(Ease(.74, 1, A)), Weight(Ease(0, .2, A) * (1 - Ease(.74, 1, A))) {}
		FVector Of(const FVector& Joint, const FVector& Rest, const FVector& Back, const FVector& Out) const
		{
			const FVector P = About(Joint, About(Joint, Rest, Back, Wind), Out, Hit);
			return FMath::Lerp(P, Rest, Home);
		}
	};

	FVector FootOf(const FAshenRaidPose& S, int32 Index, const FVector& Rest)
	{
		return S.Foot.IsValidIndex(Index) ? S.Foot[Index] : Rest;
	}
	double LiftOf(const FAshenRaidPose& S, int32 Index)
	{
		return S.Lift.IsValidIndex(Index) ? FMath::Sin(UE_DOUBLE_PI * S.Lift[Index]) : 0.0;
	}

	/** The Walking Hill goes on two legs. It is slow because it is heavy: the hips ride over whichever foot is down. */
	void PoseSkarn(const FAshenRaidPose& S, TArray<FMove>& M)
	{
		const TArray<FBone>& B = Bones_skarn;
		const double T = S.Time, Dead = S.Dead, Up = S.Up * (1 - Dead);
		const FBeat Blow(S.Attack);
		const FVector FootL = FootOf(S, 0, FVector(.13, 0, .04)), FootR = FootOf(S, 1, FVector(-.13, 0, .04));
		const double LiftL = LiftOf(S, 0), LiftR = LiftOf(S, 1);
		const double Side = S.Side, Breath = FMath::Sin(T * 1.1);
		const double Strain = S.Style == 1 ? Side * (-.42 * Blow.Wind * (1 - Blow.Hit) + .55 * Blow.Hit) * (1 - Blow.Home) : S.Style == 0 ? Side * (-.18 * Blow.Wind + .34 * Blow.Hit) * (1 - Blow.Home) : 0.0;
		const double Bow = (S.Style == 3 ? .34 * Blow.Wind - .62 * Blow.Hit : -.20 * Blow.Wind + (S.Style == 1 ? .26 : .54) * Blow.Hit) * (1 - Blow.Home);
		const double Hip = .48, Low = -.055 * S.Move - .05 * Blow.Hit * (1 - Blow.Home) - .27 * Dead - .035 * (LiftL + LiftR) * .4 + .006 * Breath;
		// The hips go over the foot that carries them.
		const double Over = (LiftR - LiftL) * .055;
		const FMove Turn = Times(RY(Strain + .10 * (LiftL - LiftR)), Times(RZ(-Over * 1.6 + .22 * Dead), RX(.10 + .10 * S.Lean + Bow - .16 * Up + .75 * Dead)));
		const FVector HipAt(Over + (FootL.X + FootR.X) * .25, Hip + Low, (FootL.Z + FootR.Z) * .25 + .03 * S.Lean);
		const FMove Body = About(Turn, FVector(0, Hip, 0), HipAt);
		M[0] = Body;
		// The head turns to them before the shoulders do.
		M[1] = About(Times(Turn, Times(RY(FMath::Clamp(S.Look * .8, -.8, .8) * (1 - Dead) - Strain * .6), RX(-.35 * Up - Bow * .5 + .25 * Dead + .03 * Breath))), B[1].A, Body.At(B[1].A));
		for (const int32 Q : { 1, -1 })
		{
			const FString Name = Q > 0 ? TEXT("BL") : TEXT("BR");
			const FVector F = (Q > 0 ? FootL : FootR), H = Body.At(FVector(Q * .12, Hip, 0));
			const double Roll = Q > 0 ? LiftL : LiftR;
			const FVector Hock = F + FVector(0, .12 + .02 * Roll, -.07 - .03 * Roll);
			FVector End;
			const FVector K = Knee(H, Hock, .22, .2, FVector(Q * .25, 0, 1), &End);
			const int32 Th = Find(B, Name + TEXT("th"));
			M[Th] = Along(B[Th].A, B[Th].B, H, K);
			M[Th + 1] = Along(B[Th + 1].A, B[Th + 1].B, K, End);
			M[Th + 2] = Along(B[Th + 2].A, B[Th + 2].B, End, F + (End - Hock));
			// The arms swing against the legs, and hang heavy.
			const int32 Ua = Find(B, Q > 0 ? TEXT("FLua") : TEXT("FRua"));
			const FVector Shoulder = Body.At(FVector(Q * .27, .92, 0));
			const FVector Other = Q > 0 ? FootR : FootL;
			const FVector Hang = Shoulder + FVector(Q * (.12 + .01 * Breath), -.40 - .02 * Breath, .12 + (Other.Z - .04) * .75);
			const bool bMine = S.Style >= 2 || Side == 0 || FMath::Sign(Side) == Q;
			FVector Back = Shoulder + FVector(Q * .05, .42, -.16), Out = Shoulder + FVector(-Q * .14, -.30, .34);
			if (S.Style == 1) { Back = Shoulder + FVector(Q * .40, .02, -.20); Out = Shoulder + FVector(-Q * .30, -.16, .32); }
			else if (S.Style == 3) { Back = Shoulder + FVector(-Q * .12, -.42, .16); Out = Shoulder + FVector(-Q * .06, .42, .12); }
			FVector Hand = bMine ? Blow.Of(Shoulder, Hang, Back, Out) : FMath::Lerp(Hang, Shoulder + FVector(Q * .26, -.30, -.16), Blow.Weight * .7);
			const FVector Raised = Shoulder + FVector(Q * .16, .40 + .02 * FMath::Sin(T * 5 + Q), .12 + .03 * FMath::Sin(T * 3.3 + Q * 2));
			Hand = About(Shoulder, Hand, Raised, Up * (1 - Blow.Weight));
			Hand = FMath::Lerp(Hand, FVector(Q * .42, .06, .38), Dead);
			FVector Wrist;
			const FVector Elbow = Knee(Shoulder, Hand, .24, .22, FVector(Q * .8, -.1, -.7), &Wrist);
			M[Ua] = Along(B[Ua].A, B[Ua].B, Shoulder, Elbow);
			M[Ua + 1] = Along(B[Ua + 1].A, B[Ua + 1].B, Elbow, Wrist);
		}
	}

	/** The Sun-Eater: a scorpion whose feet stay where the ground is. */
	void PoseAsh(const FAshenRaidPose& S, TArray<FMove>& M)
	{
		const TArray<FBone>& B = Bones_ash;
		const double T = S.Time, Dead = S.Dead, Dig = S.Dig, Up = S.Up, A = S.Attack, Mv = S.Move, Ph = S.Phase;
		const double WindAll = Ease(0, .42, A) * (1 - Ease(.42, .56, A)), HitAll = Ease(.42, .56, A) * (1 - Ease(.74, 1, A)), Br = FMath::Sin(T * 1.5);
		// Down is the tail's work; across and pounding are the claws'.
		const double Tail = S.Style == 0 ? 1 : .35, Wind = WindAll * Tail, Hit = HitAll * Tail;
		const double Y = -.02 + .012 * Br + .016 * Mv * FMath::Sin(Ph * 2) - .27 * Dead - .05 * Wind + .04 * Hit + .06 * Up;
		const double Pitch = -.05 * Wind + .10 * Hit - .10 * Up + .34 * Dig * (1 - Dig) * 4;
		const FMove Rb = Times(RY(.12 * S.Bend + (S.Style == 1 ? S.Side * (-.16 * WindAll + .24 * HitAll) : 0)), Times(RZ(.05 * Mv * FMath::Sin(Ph) + .16 * Dead - .05 * S.Bend), RX(Pitch + .05 * S.Lean)));
		const FMove Body = About(Rb, FVector(0, .42, 0), FVector(0, .42 + Y - 1.75 * Dig, .05 * Hit - .05 * Wind));
		M[0] = Body;
		// Each joint of the tail turns a little further than the last.
		FMove R = Rb;
		FVector J = Body.At(B[1].A);
		const double Sway = FMath::Sin(T * .9) * .10 + FMath::Sin(T * 2.3) * .03;
		for (int32 K = 1; K <= 5; ++K)
		{
			const double P = K == 1 ? -.025 * Br - .34 * Wind + .40 * Hit - .10 * Up - .55 * Dead - .5 * Dig
				: K == 5 ? .10 * Br - .30 * Wind + .62 * Hit - .85 * Up + .3 * Dead : -.13 * Wind + .20 * Hit - .17 * Up - .24 * Dead + .02 * Br;
			const double Yaw = -.16 * S.Bend * K * .5 + Sway * (1 - Dead) * (.5 + K * .18) * (1 - Hit) + .20 * Dead;
			R = Times(R, Times(RZ(-Yaw), RX(P)));
			M[K] = About(R, B[K].A, J);
			J = M[K].At(B[K].B);
		}
		for (const int32 Q : { 1, -1 })
		{
			const int32 O = Find(B, Q > 0 ? TEXT("cuL") : TEXT("cuR"));
			const double L = Q > 0 ? 0 : 1.7, Sn = S.Snap * FMath::Max(0.0, FMath::Sin(T * 9 + L));
			const double Mine = S.Style == 0 ? .55 : S.Style == 2 || S.Style == 3 || S.Side == 0 || FMath::Sign(S.Side) == Q ? 1.7 : .2, Cock = WindAll * Mine, Snip = HitAll * Mine;
			const FMove U = Times(Rb, Times(RY(Q * (.10 * FMath::Sin(T * 1.1 + L) + .32 * Cock - .26 * Snip + .24 * Up)), RX(-.06 * Br - .35 * Cock + .20 * Snip - .55 * Up + .45 * Dead)));
			M[O] = About(U, B[O].A, Body.At(B[O].A));
			const FMove V = Times(U, Times(RY(Q * (-.10 + .10 * FMath::Sin(T * 1.3 + L) + .25 * Cock - .34 * Snip)), RX(-.12 * Up - .15 * Cock + .2 * Snip)));
			M[O + 1] = About(V, B[O + 1].A, M[O].At(B[O].B));
			const double Gape = .10 + .07 * FMath::Sin(T * 1.7 + L) + .42 * Cock + .40 * Up - .10 * Snip + .35 * Sn;
			M[O + 2] = About(Times(V, RY(Q * Gape)), B[O + 2].A, M[O + 1].At(B[O + 2].A));
		}
		for (int32 I = 0; I < 4; ++I)
		{
			for (const int32 Q : { 1, -1 })
			{
				const int32 O = Find(B, FString::Printf(TEXT("u%d%s"), I, Q > 0 ? TEXT("L") : TEXT("R")));
				const FVector F0 = I < 3 ? B[O + 1].B : B[O].B;
				const FVector Stood = FootOf(S, I * 2 + (Q > 0 ? 0 : 1), F0);
				const FVector F(Stood.X * (1 + .10 * Dead), Stood.Y - 1.9 * Dig * Ease(.3, 1, Dig), Stood.Z), H = Body.At(B[O].A);
				if (I < 3)
				{
					FVector End;
					const FVector K = Knee(H, F, (B[O].B - B[O].A).Size(), (B[O + 1].B - B[O + 1].A).Size(), FVector(Q * (.35 + .9 * Dead), 1, .1 * (1 - I)), &End);
					M[O] = Along(B[O].A, B[O].B, H, K);
					M[O + 1] = Along(B[O + 1].A, B[O + 1].B, K, End);
				}
				else
				{
					M[O] = Along(B[O].A, B[O].B, H, F);
				}
			}
		}
	}

	/** For bodies whose bones each turn on the one above. */
	struct FChain
	{
		const TArray<FBone>& B;
		TArray<FMove>& M;
		TArray<FMove> R;
		FChain(const TArray<FBone>& InB, TArray<FMove>& InM) : B(InB), M(InM) { R.SetNum(B.Num()); }
		void Root(const FVector& At, const FMove& Local)
		{
			R[0] = Local;
			M[0] = About(Local, B[0].A, At);
		}
		void Set(int32 I, const FMove& Local)
		{
			R[I] = Times(R[B[I].Parent], Local);
			M[I] = About(R[I], B[I].A, M[B[I].Parent].At(B[I].A));
		}
	};

	/** The Winter Under the Mountain: an old dragon, wings half raised. */
	void PoseHrim(const FAshenRaidPose& S, TArray<FMove>& M)
	{
		const double T = S.Time, Dead = S.Dead, Up = S.Up, Low = S.Low, Turn = S.Turn, Flap = S.Flap, A = S.Attack, W = S.Move, Ph = S.Phase;
		const double WindAll = Ease(0, .42, A) * (1 - Ease(.42, .56, A)), HitAll = Ease(.42, .56, A) * (1 - Ease(.74, 1, A)), Br = FMath::Sin(T * 1.15);
		// Across is a bite that swings the whole neck; down and pounding are the forefeet's.
		const double Wind = WindAll * (S.Style == 1 ? 1.25 : .45), Hit = HitAll * (S.Style == 1 ? 1.25 : .4), Stomp = S.Style >= 2 ? WindAll : 0, Swing = S.Style == 1 ? S.Side * (WindAll - HitAll) : 0, Fly = S.Aloft;
		FChain C(Bones_hrim, M);
		C.Root(Bones_hrim[0].A + FVector(0, .006 * Br + .022 * W * FMath::Abs(FMath::Sin(Ph)) - .50 * Dead + .10 * Up + .14 * Stomp - .05 * HitAll, .04 * S.Lean), Times(Times(RY(.03 * W * FMath::Sin(Ph) + .10 * S.Bend), RZ(S.Bank * Fly)), Times(Times(RX(-S.Climb * Fly), RX(-.20 * Up - .34 * Stomp + .10 * HitAll + .16 * Fly)), RZ(.22 * Dead - .07 * S.Bend - .22 * Fly * S.Bend))));
		C.Set(1, RX(.015 * Br - .30 * Up + .06 * Low));
		C.Set(2, Times(RY(.45 * Turn + .30 * S.Look * (1 - Dead) + .55 * Swing + .07 * FMath::Sin(T * .6) * (1 - Dead)), RX(.03 * Br - .14 * Up - .22 * Wind + .34 * Hit + .34 * Low + .45 * Dead)));
		C.Set(3, Times(RY(.40 * Turn + .30 * S.Look * (1 - Dead) + .35 * Swing + .08 * FMath::Sin(T * .6 - .8) * (1 - Dead)), RX(-.04 * Br + .02 * Up - .16 * Wind + .26 * Hit + .26 * Low + .35 * Dead)));
		C.Set(4, Times(RY(.16 * Turn + .10 * FMath::Sin(T * .47) * (1 - Hit) * (1 - Low)), Times(RX(.04 * FMath::Sin(T * .9) + .16 * Up - .55 * Low + .1 * Hit + .1 * Dead), RZ(.05 * FMath::Sin(T * .71) + .3 * Dead))));
		C.Set(5, RX(.03 + .03 * FMath::Sin(T * 1.7) + .55 * S.Open + .28 * Wind + .1 * Dead));
		for (int32 K = 0; K < 4; ++K)
		{
			C.Set(6 + K, Times(RY((.07 + .05 * K) * FMath::Sin(T * 1.1 - K * .9) * (1 - Dead) + .10 * W * FMath::Sin(Ph - K * .8) - .12 * Turn - .13 * S.Bend), RX((K < 2 ? -.10 : .06) * Up + .05 * Dead)));
		}
		for (const int32 Q : { 1, -1 })
		{
			const TArray<FBone>& B = Bones_hrim;
			const bool bMine = S.Style >= 2 || S.Side == 0 || FMath::Sign(S.Side) == Q;
			// Forefeet from the chest, hind feet from the haunches; each stands where it was put down.
			for (int32 Pair = 0; Pair < 2; ++Pair)
			{
				const int32 I = Pair ? (Q > 0 ? 16 : 19) : (Q > 0 ? 10 : 13), Index = Pair * 2 + (Q > 0 ? 0 : 1);
				const FMove& From = Pair ? M[0] : M[1];
				const FVector H = From.At(B[I].A), Rest = B[I + 2].B, Carried = From.At(Rest);
				FVector F = FootOf(S, Index, Rest);
				double Curl = LiftOf(S, Index) * .7;
				if (Pair == 0)
				{
					const double Reared = FMath::Clamp(Up + Stomp, 0.0, 1.0);
					F = FMath::Lerp(F, Carried + FVector(0, .10, .12), Reared);
					Curl += Reared * .6;
					if (bMine && S.Style == 0)
					{
						// Drawn up and back, then raked down through where they stand.
						F = FMath::Lerp(F, H + FVector(Q * .10, -.28, .30), WindAll);
						F = FMath::Lerp(F, FVector(-Q * .10, .05, 1.02), HitAll);
						Curl += WindAll * .8;
					}
				}
				// In the air they are drawn up under her; dead, they fold.
				F = FMath::Lerp(F, H + (Pair ? FVector(Q * .06, -.42, -.42) : FVector(Q * .02, -.40, -.16)), Fly);
				F = FMath::Lerp(F, Rest + FVector(Q * .34, .02, Pair ? -.10 : .22), Dead);
				Curl = Curl * (1 - Dead) + .9 * Fly;
				const FVector Paw = (B[I + 2].A - Rest), Wrist = F + RX(Curl).Turn(Paw);
				FVector End;
				const FVector K = Knee(H, Wrist, (B[I].B - B[I].A).Size(), (B[I + 1].B - B[I + 1].A).Size(), Pair ? FVector(Q * .3, .2, 1) : FVector(Q * .5, 0, -1), &End);
				M[I] = Along(B[I].A, B[I].B, H, K);
				M[I + 1] = Along(B[I + 1].A, B[I + 1].B, K, End);
				M[I + 2] = Along(B[I + 2].A, B[I + 2].B, End, F + (End - Wrist));
			}
			const int32 V = Q > 0 ? 22 : 25;
			// Down hard and up easily: a wing as long as a street does not flutter. Gliding, they are held out flat and only tremble.
			const double Still = S.Glide, Stroke = FMath::Sin(S.Beat + .45 * FMath::Sin(S.Beat)), Beat = FMath::Sin(T * 1.3) * (1 - Flap) * .04 + Flap * FMath::Lerp(.14 + .60 * Stroke, .20 + .02 * FMath::Sin(T * 5.0), Still), Raised = Beat + (1 - Flap) * .42 * Up;
			// Dead, the wings settle open on the ground on either side of her.
			C.Set(V, Times(RY(Q * (.12 * W + .10 * Up + .16 * Dead)), RZ(Q * (.62 * Raised * (1 - Dead) - .10 * Dead))));
			C.Set(V + 1, RZ(Q * (.27 * Flap * (1 - Still) * FMath::Sin(S.Beat - 1.0) - .06 * Flap * Still + .12 * Up - .05 * Dead)));
			C.Set(V + 2, Times(RY(Q * .06 * Dead), RZ(Q * (.24 * Flap * (1 - Still) * FMath::Sin(S.Beat - 1.9) - .05 * Flap * Still + .10 * Up - .04 * Dead))));
		}
	}

	/** Mother Vhool hauls herself along on her hands. */
	void PoseVhool(const FAshenRaidPose& S, TArray<FMove>& M)
	{
		const double T = S.Time, Dead = S.Dead, Up = S.Up, A = S.Attack, W = S.Move, Ph = S.Phase;
		const double Wind = Ease(0, .42, A) * (1 - Ease(.42, .56, A)), Hit = Ease(.42, .56, A) * (1 - Ease(.74, 1, A)), Br = FMath::Sin(T * 1.35);
		const FVector HandL = FootOf(S, 0, Bones_vhool[14].B), HandR = FootOf(S, 1, Bones_vhool[17].B);
		// She hauls: the chest goes toward whichever hand has hold, and the belly slides after.
		const double Pulled = (HandL.Z + HandR.Z) * .5 - Bones_vhool[14].B.Z, Roll = (LiftOf(S, 0) - LiftOf(S, 1)) * .13;
		FChain C(Bones_vhool, M);
		C.Root(Bones_vhool[0].A + FVector(0, .008 * Br - .06 * Dead + .02 * W * FMath::Abs(FMath::Sin(Ph)), .05 * Hit), Times(RY(.05 * W * FMath::Sin(Ph) + .10 * S.Bend), RZ(.12 * Dead - Roll * .4)));
		C.Set(1, Times(Times(RY(.16 * S.Look * (1 - Dead)), RZ(-Roll)), RX(.10 * Pulled + .02 * Br - .20 * Up - .14 * Wind + .22 * Hit + .45 * Dead)));
		C.Set(2, Times(RX(.02 * Br - .12 * Up - .10 * Wind + .18 * Hit + .3 * Dead), RY((.06 * FMath::Sin(T * .7) + .22 * S.Look + (S.Style == 1 ? S.Side * (-.35 * Wind + .5 * Hit) : 0)) * (1 - Dead))));
		C.Set(3, Times(RX(.05 * FMath::Sin(T * 1.1) - .24 * Up - .2 * Wind + .3 * Hit + .35 * Dead), RY((.14 * FMath::Sin(T * .55) * (1 - Hit) + .35 * S.Look) * (1 - Dead))));
		C.Set(4, Times(RX(-.10 * Up + .1 * Hit), RZ(.06 * FMath::Sin(T * .83) + .25 * Dead)));
		C.Set(5, RX(.07 + .05 * FMath::Sin(T * 2.1) + .42 * S.Open + .34 * Wind + .20 * Hit + .4 * Dead));
		C.Set(6, Times(RZ(.10 * FMath::Sin(T * 1.7)), RX(.10 * FMath::Sin(T * 1.2) - .3 * Up + .35 * Hit + .7 * Dead)));
		C.Set(7, Times(RZ(.16 * FMath::Sin(T * 1.7 - 1)), RX(.16 * FMath::Sin(T * 1.2 - 1.2) - .2 * Up + .3 * Hit + .8 * Dead)));
		for (int32 K = 0; K < 4; ++K)
		{
			C.Set(8 + K, RY((.10 + .05 * K) * FMath::Sin(T * 1.25 - K * .9 + Ph * W) * (1 - Dead) + (.12 + .08 * W) * FMath::Sin(Ph - K * .8) * W - .15 * S.Bend));
		}
		for (const int32 Q : { 1, -1 })
		{
			const TArray<FBone>& B = Bones_vhool;
			const int32 O = Q > 0 ? 12 : 15;
			const bool bMine = S.Style >= 2 || S.Side == 0 || FMath::Sign(S.Side) == Q;
			const FVector H = M[2].At(B[O].A), Rest = B[O + 2].B;
			FVector F = Q > 0 ? HandL : HandR;
			double Curl = LiftOf(S, Q > 0 ? 0 : 1) * .8;
			if (bMine)
			{
				const FVector Back = S.Style == 1 ? H + FVector(Q * .75, -.10, -.10) : H + FVector(Q * .25, .72, .12), Out = S.Style == 1 ? FVector(-Q * .55, .35, 1.45) : FVector(Q * .22, .05, 1.42);
				F = About(H, F, Back, Wind);
				F = FMath::Lerp(F, Out, Hit);
				Curl += Wind * .5;
			}
			F = About(H, F, H + FVector(Q * .50, .70 + .04 * FMath::Sin(T * 4 + Q), .25), Up * (1 - Dead) * (1 - FMath::Max(Wind, Hit)) * .85);
			F = FMath::Lerp(F, FVector(Q * 1.25, .04, .75), Dead);
			const FVector Wrist = F + RX(Curl).Turn(B[O + 2].A - Rest);
			FVector End;
			const FVector K = Knee(H, Wrist, (B[O].B - B[O].A).Size(), (B[O + 1].B - B[O + 1].A).Size(), FVector(Q * .8, .9, -.35), &End);
			M[O] = Along(B[O].A, B[O].B, H, K);
			M[O + 1] = Along(B[O + 1].A, B[O + 1].B, K, End);
			M[O + 2] = Along(B[O + 2].A, B[O + 2].B, End, F + (End - Wrist));
		}
	}
}

UAshenRaidBody::UAshenRaidBody()
{
	PrimaryComponentTick.bCanEverTick = true;
}

USceneComponent* UAshenRaidBody::Wear(USceneComponent* Parent, FName InKind, float Scale, float Feet, bool bInYoung, int32 Face)
{
	Kind = InKind;
	bYoung = bInYoung;
	const FString File = FString(Kind == TEXT("ash") ? TEXT("ashk") : *Kind.ToString()) + TEXT("_rigged");
	auto Find_ = [](const FString& Name) { return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Rigged/%s/%s/SkeletalMeshes/%s.%s"), *Name, *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	USkeletalMesh* Asset = Face > 1 ? Find_(File.Replace(TEXT("_rigged"), *FString::Printf(TEXT("%d_rigged"), Face))) : nullptr;
	bOwnFace = Asset != nullptr;
	Asset = Asset ? Asset : Find_(File);
	if (!Asset || !Parent)
	{
		UE_LOG(LogTemp, Error, TEXT("Ashen: no body for the raid boss %s"), *File);
		return nullptr;
	}
	Bones = Kind == TEXT("skarn") ? &Bones_skarn : Kind == TEXT("ash") ? &Bones_ash : Kind == TEXT("hrim") ? &Bones_hrim : &Bones_vhool;
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	TArray<FTransform> InMesh;
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const int32 Above = Skeleton.GetParentIndex(Index);
		InMesh.Add(Above == INDEX_NONE ? Skeleton.GetRefBonePose()[Index] : Skeleton.GetRefBonePose()[Index] * InMesh[Above]);
	}
	for (const FBone& Bone : *Bones)
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone.Name);
		Names.Add(Index == INDEX_NONE ? NAME_None : FName(Bone.Name));
		Rest.Add(Index == INDEX_NONE ? FTransform::Identity : InMesh[Index]);
	}
	Mesh = NewObject<UPoseableMeshComponent>(Parent->GetOwner());
	Mesh->SetSkinnedAssetAndUpdate(Asset);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetBoundsScale(2.5f);
	Mesh->SetupAttachment(Parent);
	Mesh->RegisterComponent();
	// The files face +Y; actors face +X.
	Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Feet), FRotator(0.f, -90.f, 0.f));
	Mesh->SetRelativeScale3D(FVector(Scale));
	Pose.Time = FMath::FRandRange(0.f, 20.f);
	Pose.Dig = bYoung && Kind == TEXT("ash") ? 1.f : 0.f;
	Apply();
	return Mesh;
}

void UAshenRaidBody::Apply()
{
	if (!Mesh || !Bones)
	{
		return;
	}
	TArray<FMove> Moves;
	Moves.SetNum(Bones->Num());
	if (Kind == TEXT("skarn")) PoseSkarn(Pose, Moves);
	else if (Kind == TEXT("ash")) PoseAsh(Pose, Moves);
	else if (Kind == TEXT("hrim")) PoseHrim(Pose, Moves);
	else PoseVhool(Pose, Moves);
	for (int32 Index = 0; Index < Moves.Num(); ++Index)
	{
		if (Names[Index].IsNone())
		{
			continue;
		}
		const FMove& Move = Moves[Index];
		const FTransform& At = Rest[Index];
		const FTransform Change(FMatrix(Swap(Move.Turn(Swap(FVector::XAxisVector))), Swap(Move.Turn(Swap(FVector::YAxisVector))), Swap(Move.Turn(Swap(FVector::ZAxisVector))), FVector::ZeroVector));
		const FVector Joint = Swap(Move.At(Swap(At.GetLocation()) / Units)) * Units;
		Mesh->SetBoneTransformByName(Names[Index], FTransform(Change.GetRotation() * At.GetRotation(), Joint, At.GetScale3D()), EBoneSpaces::ComponentSpace);
	}
	Mesh->RefreshBoneTransforms();
	Mesh->SetVisibility(Pose.Dig < 0.995f);
}

void UAshenRaidBody::Steep(const FLinearColor& Dye)
{
	for (int32 Slot = 0; Mesh && Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Base = Mesh->GetMaterial(Slot);
		FLinearColor Own;
		if (Base && Base->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Dye")), Own))
		{
			UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base, Mesh);
			Dyed->SetVectorParameterValue(TEXT("Dye"), Dye);
			Mesh->SetMaterial(Slot, Dyed);
		}
	}
}

TArray<FVector> UAshenRaidBody::Walk(float DeltaTime)
{
	TArray<FVector> Down;
	if (!Mesh || !Bones || DeltaTime <= 0.f)
	{
		return Down;
	}
	// How each kind goes: which bones end in feet, how far one may be left behind, how long a step takes, and how high it is.
	struct FGoing { TArray<const TCHAR*> Feet; double Slack, Takes, High; };
	static const FGoing Hill = { { TEXT("BLft"), TEXT("BRft") }, .13, .52, .10 }, Sting = { { TEXT("l0L"), TEXT("l0R"), TEXT("l1L"), TEXT("l1R"), TEXT("l2L"), TEXT("l2R"), TEXT("u3L"), TEXT("u3R") }, .12, .20, .13 },
		Wyrm = { { TEXT("haL"), TEXT("haR"), TEXT("ftL"), TEXT("ftR") }, .15, .42, .13 }, Mother = { { TEXT("haL"), TEXT("haR") }, .22, .55, .20 };
	const FGoing& Way = Kind == TEXT("skarn") ? Hill : Kind == TEXT("ash") ? Sting : Kind == TEXT("hrim") ? Wyrm : Mother;
	const FTransform Here = Mesh->GetComponentTransform();
	auto Inward = [&Here](const FVector& Where) { return Swap(Here.InverseTransformPosition(Where)) / Units; };
	auto Outward = [&Here](const FVector& Where) { return Here.TransformPosition(Swap(Where) * Units); };
	const FVector Now = Here.GetLocation();
	const bool bFresh = Steps.Num() != Way.Feet.Num() || FVector::Dist(Now, LastAt) > 700.0;
	const FVector Pace = bFresh ? FVector::ZeroVector : (Now - LastAt) / DeltaTime;
	Going = FMath::Lerp(Going, FVector(Pace.X, Pace.Y, 0.0), 1.0 - FMath::Exp(-6.0 * DeltaTime));
	LastAt = Now;
	const double Big = Here.GetScale3D().Z * Units;
	const int32 Count = Way.Feet.Num();
	Pose.Foot.SetNum(Count);
	Pose.Lift.SetNum(Count);
	if (bFresh)
	{
		Steps.Reset();
		Steps.SetNum(Count);
	}
	const float Takes = Way.Takes * (bYoung ? .6 : 1.0) / FMath::Clamp(1.0 + Going.Size() / Big * .5, 1.0, 1.6);
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Bone = Find(*Bones, Way.Feet[I]);
		FVector Rests = (*Bones)[Bone].B;
		Rests.Y = 0.0;
		const FVector Home = Outward(Rests);
		FStep& Step = Steps[I];
		if (bFresh)
		{
			Step.From = Step.To = Home;
		}
		if (Step.Through >= 0.f)
		{
			Step.Through += DeltaTime / Takes;
			// It is put down ahead of where the body will be.
			Step.To = Home + Going * Takes * .55;
			if (Step.Through >= 1.f)
			{
				Step.Through = -1.f;
				Step.From = Step.To;
				Down.Add(Step.To);
			}
		}
		else if (FVector::Dist2D(Step.From, Home) > Way.Slack * Big * (.75 + .25 * FMath::Sin(I * 2.4)))
		{
			// Never two that hold each other up at once: left with right, and across from fore to hind.
			bool bHeld = false;
			for (int32 J = 0; J < Count; ++J)
			{
				const bool bTogether = Count == 8 ? ((I / 2 + I) % 2) == ((J / 2 + J) % 2) : Count == 4 ? ((I == 0 || I == 3) == (J == 0 || J == 3)) : false;
				bHeld |= J != I && !bTogether && Steps[J].Through >= 0.f && Steps[J].Through < .8f;
			}
			if (!bHeld || FVector::Dist2D(Step.From, Home) > Way.Slack * Big * 3.0)
			{
				Step.Through = 0.f;
			}
		}
		const double U = FMath::Max(Step.Through, 0.f);
		FVector At = Step.Through >= 0.f ? FMath::Lerp(Step.From, Step.To, Ease(.08, .92, U)) : Step.From;
		At.Z = Now.Z;
		FVector Own = Inward(At);
		Own.Y = (*Bones)[Bone].B.Y + Way.High * FMath::Sin(UE_DOUBLE_PI * U);
		Pose.Foot[I] = Own;
		Pose.Lift[I] = U;
	}
	return Down;
}

FVector UAshenRaidBody::Tip(FName Bone) const
{
	const int32 Index = Bones ? Names.IndexOfByKey(Bone) : INDEX_NONE;
	if (!Mesh || Index == INDEX_NONE)
	{
		return Mesh ? Mesh->GetComponentLocation() : FVector::ZeroVector;
	}
	// The far end lies where the bone carries it from rest.
	const FTransform Now = Mesh->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
	const FVector End = Swap((*Bones)[Index].B) * Units;
	return Mesh->GetComponentTransform().TransformPosition((Rest[Index].Inverse() * Now).TransformPosition(End));
}

void UAshenRaidBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	if (!bYoung || !Mesh || !Owner)
	{
		return;
	}
	Age += DeltaTime;
	const float Speed = Owner->GetVelocity().Size2D();
	const bool bAlive = AshenCombat::IsAlive(Owner);
	Pose.Time += DeltaTime * (Kind == TEXT("vhool") ? 2.2f : 1.4f);
	Pose.Move = FMath::FInterpTo(Pose.Move, FMath::Clamp(Speed / 200.f, 0.f, 1.f), DeltaTime, 8.f);
	Pose.Phase = FMath::Fmod(Pose.Phase + FMath::Min(Speed * 0.045f, 20.f) * DeltaTime, UE_TWO_PI);
	Pose.Dig = Kind == TEXT("ash") ? FMath::Max(0.f, 1.f - Age / 0.9f) : 0.f;
	Pose.Snap = Kind == TEXT("ash") ? 1.f : 0.f;
	Pose.Open = 0.5f + 0.5f * FMath::Sin(Pose.Time * 3.f);
	Pose.Dead = bAlive ? 0.f : FMath::Min(1.f, Pose.Dead + DeltaTime * 1.4f);
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	const bool bSwinging = Anim && Anim->IsAnyMontagePlaying();
	Blow = bSwinging && !bWasSwinging ? 0.f : Blow;
	bWasSwinging = bSwinging;
	Blow = Blow >= 0.f ? Blow + DeltaTime / 0.6f : Blow;
	Blow = Blow > 1.f ? -1.f : Blow;
	Pose.Attack = FMath::Max(Blow, 0.f);
	Walk(DeltaTime);
	Apply();
}
