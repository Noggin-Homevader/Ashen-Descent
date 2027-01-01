#include "AshenRaid.h"

#include "AshenCombat.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "GameFramework/Character.h"

// Every move of the four raids, with Ashen Descent's own timings, places and strengths.

namespace
{
	float& FieldX = FAshenRaidField::X;
	float& FieldY = FAshenRaidField::Y;
	/** How far out from its middle a boss reaches. */
	constexpr float Bulk = 150.f;

	FVector2D Ray(double Angle, double Length)
	{
		return FVector2D(FMath::Cos(Angle) * Length, FMath::Sin(Angle) * Length);
	}
	double Spin() { return FMath::FRand() * UE_DOUBLE_TWO_PI; }
}

float AAshenRaid::StartMove(FName Move)
{
	const FVector2D Hero = HeroAt();
	const double Toward = FMath::Atan2(Hero.Y - At.Y, Hero.X - At.X);
	const int32 Deep = FMath::Max(1, FloorNumber / 10);

	if (Move == TEXT("cleave"))
	{
		Facing = FMath::RadiansToDegrees(Toward);
		for (int32 I = -8; I <= 8; ++I)
		{
			for (int32 J = 0; J < 5; ++J)
			{
				Zone(At + Ray(Toward + I * .1, Bulk + 14 + J * 41), 1.35f, 33 + J * 3, 1.7f);
			}
		}
		return 1.5f;
	}
	if (Move == TEXT("slams"))
	{
		const int32 Count = 3 + FMath::Min(3, Phase);
		for (int32 K = 0; K < Count; ++K)
		{
			Later(K * .75f, [this] { if (Able()) Zone(HeroAt() + HeroGoing() * .35, .95f, 62, 1.6f); });
		}
		return Count * .75f + .5f;
	}
	if (Move == TEXT("rings"))
	{
		const float Reach[] = { 200, 282, 366 };
		const int32 Many[] = { 26, 36, 48 };
		for (int32 Ring = 0; Ring < 3; ++Ring)
		{
			for (int32 I = 0; I < Many[Ring]; ++I)
			{
				Zone(At + Ray(I * UE_DOUBLE_TWO_PI / Many[Ring], Reach[Ring]), 1.6f, 56, 2.f);
			}
		}
		Zone(At, 2.95f, 188, 2.4f);
		if (Phase >= 2)
		{
			Later(2.f, [this] { if (Able()) Zone(HeroAt(), 1.5f, 48, 1.5f); });
		}
		return 3.1f;
	}
	if (Move == TEXT("beam"))
	{
		BeamWay = FMath::RandBool() ? 1.f : -1.f;
		BeamAt = Toward + BeamWay * .9f;
		return 8.5f;
	}
	if (Move == TEXT("crawl"))
	{
		for (int32 K = 0; K < 24; ++K)
		{
			Later(.5f + K * .27f, [this] { if (Able()) Zone(HeroAt(), .85f, 46, 1.25f); });
		}
		return 7.4f;
	}
	if (Move == TEXT("lanes"))
	{
		const int32 Waves = 3 + (Phase >= 2) + (Phase >= 4);
		for (int32 K = 0; K < Waves; ++K)
		{
			Later(K * 1.5f, [this]
			{
				if (!Able())
				{
					return;
				}
				// One line through where they stand, and others beside it.
				const double Angle = Spin();
				const FVector2D Way = Ray(Angle, 1.0), Aside(-Way.Y, Way.X), Through = HeroAt();
				for (int32 Row = -3; Row <= 3; ++Row)
				{
					for (float Q = -900.f; Q <= 900.f; Q += 24.f)
					{
						const FVector2D Spot = Through + Aside * (Row * 178.0) + Way * Q;
						if (FMath::Square(Spot.X / FieldX) + FMath::Square(Spot.Y / FieldY) < 1.0)
						{
							Zone(Spot, 1.35f, 38, 1.5f);
						}
					}
				}
			});
		}
		return Waves * 1.5f + .4f;
	}
	if (Move == TEXT("seeds"))
	{
		const int32 Count = 4 + Phase / 2;
		const double From = Spin();
		for (int32 K = 0; K < Count; ++K)
		{
			Seeds.Add({ Within(At + Ray(From + K * UE_DOUBLE_TWO_PI / Count, Bulk + 90 + 130 * FMath::FRand()), 70), false });
		}
		return 6.2f + Count * 1.05f;
	}
	if (Move == TEXT("doors"))
	{
		Door = Toward + (FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(.7f, 1.3f);
		for (int32 K = 1; K <= 3; ++K)
		{
			Later(K * 2.7f - .05f, [this, K]
			{
				if (!Able() || Casting != TEXT("doors"))
				{
					return;
				}
				const FVector2D To = HeroAt() - At;
				Boom(At, 900);
				Slam(Door);
				AshenVoice::Play(this, TEXT("boom"));
				if (FMath::Abs(FMath::FindDeltaAngleRadians(float(FMath::Atan2(To.Y, To.X)), Door)) < .56f)
				{
					Tell(TEXT("Spared"), 1.2f);
				}
				else
				{
					Share(.42f * FMath::Min(Power, 2.f) / 1.4f);
				}
				Door += (FMath::RandBool() ? 1.f : -1.f) * FMath::FRandRange(1.f, 1.7f);
			});
		}
		return 3 * 2.7f + .1f;
	}
	if (Move == TEXT("kings"))
	{
		Tell(TEXT("Its guard rises. Nothing harms it while they stand."), 4.f);
		CallYoung(4, 2, Bulk + 90);
		return 2.f;
	}
	if (Move == TEXT("mirror"))
	{
		Facing = FMath::RadiansToDegrees(Toward);
		Echo(3.1f);
		TArray<FVector2D> Three = ShadeAt;
		Three.Add(At);
		for (const FVector2D& From : Three)
		{
			const double Way = FMath::Atan2(Hero.Y - From.Y, Hero.X - From.X);
			for (int32 I = -2; I <= 2; ++I)
			{
				for (int32 J = 0; J < 4; ++J)
				{
					Zone(From + Ray(Way + I * .24, 110 + J * 62), 1.5f, 36 + J * 4, 1.7f);
				}
			}
		}
		return 2.4f;
	}
	if (Move == TEXT("flight"))
	{
		// Up, then three passes along the line that is marked, and down in the middle of it all.
		const int32 Passes = Phase >= 3 ? 4 : 3;
		for (int32 K = 0; K < Passes; ++K)
		{
			Later(1.5f + K * 2.5f, [this]
			{
				if (!Able() || Casting != TEXT("flight"))
				{
					return;
				}
				const FVector2D Way = (HeroAt() - At).GetSafeNormal(), Through = HeroAt();
				DashFrom = Within(Through - Way * 620.0, 30);
				DashTo = Within(Through + Way * 620.0, 30);
				const FVector2D From = DashFrom, Along = DashTo - DashFrom;
				// Round by the near side of the field, in one sweep.
				const FVector2D Ahead(FMath::Cos(FMath::DegreesToRadians(Facing)), FMath::Sin(FMath::DegreesToRadians(Facing)));
				WheelFrom = At;
				WheelBy = Within(At + Ahead * 260.0 + (DashFrom - At) * .35, 10);
				WheelFor = 0.f;
				WheelTime = 1.22f;
				const FVector2D Aside = FVector2D(-Along.Y, Along.X).GetSafeNormal();
				for (float U = 0.f; U <= 1.f; U += .062f)
				{
					for (int32 Row = -1; Row <= 1; ++Row)
					{
						Zone(From + Along * U + Aside * (Row * 66.0), 1.3f + U * .72f, 54, 1.8f);
					}
				}
				Later(1.25f, [this] { if (Able() && Casting == TEXT("flight")) { DashFor = 0.f; DashTime = .82f; } });
			});
		}
		Later(1.5f + Passes * 2.5f, [this] { if (Able()) { Zone(At, 1.2f, 210, 2.2f); } });
		return 1.5f + Passes * 2.5f + 1.35f;
	}
	if (Move == TEXT("doom"))
	{
		ChantHP = AshenCombat::GetNumber(Boss, TEXT("Current HP"));
		ChantStuns = 0.f;
		Broken = 0.f;
		return 11.f - FMath::Min(2.5f, Deep * .2f);
	}
	if (Move == TEXT("menhirs") || Move == TEXT("deepfreeze"))
	{
		const bool bIce = Move == TEXT("deepfreeze");
		const double From = Spin();
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector2D Spot = !bIce && I == 0 && FVector2D::Distance(Hero, At) > Bulk + 150 ? Within(Hero + (At - Hero).GetSafeNormal() * 75.0, 90) : Within(At + Ray(From + I / 3.0 * UE_DOUBLE_TWO_PI, Bulk + (bIce ? 240 : 230)), 90);
			if (Safe.ContainsByPredicate([&Spot](const FSafe& Each) { return FVector2D::Distance(Each.At, Spot) < 150; }))
			{
				continue;
			}
			Safe.Add({ Spot, bIce ? 54.f : 52.f });
			Zone(Spot, bIce ? 1.6f : 1.7f, bIce ? 62 : 64, 2.f);
			Falling.Add({ Put(bIce ? TEXT("r4ice") : TEXT("rwstone"), Spot, bIce ? 175 : 185, I * 2.1f, 0.f, 3000.f), Spot, bIce ? 2 : 1, static_cast<float>(I) });
		}
		return 8.4f;
	}
	if (Move == TEXT("tower"))
	{
		const FVector2D Spot = Within(Ray(Spin(), 300), 130);
		Safe.Add({ Spot, 104 });
		Falling.Add({ Put(TEXT("rwruin"), Spot, 330, 1.2f, 0.f, 3000.f), Spot, 3, 0.f });
		return 6.4f;
	}
	if (Move == TEXT("watch"))
	{
		Tell(TEXT("The garrison wakes"));
		CallYoung(1, 4, Bulk + 60);
		Later(26.f, [this]
		{
			const int32 Left = Living(1);
			if (Able() && Left)
			{
				Power *= 1.f + .05f * Left;
				const double Most = AshenCombat::GetNumber(Boss, TEXT("Max HP"));
				AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Min(Most, AshenCombat::GetNumber(Boss, TEXT("Current HP")) + Most * .012 * Left));
				Boom(At, 240);
				Tell(FString::Printf(TEXT("%d of the watch still stand. The lamp burns brighter, and %s grows stronger."), Left, Def->Name), 4.f);
			}
		});
		return 1.8f;
	}
	if (Move == TEXT("landslide") || Move == TEXT("blacktide"))
	{
		// Bands of falling ground from one side to the other, with one gap to run through.
		const bool bTide = Move == TEXT("blacktide");
		const int32 Waves = Phase >= 3 ? 4 : 3;
		const bool bAcross = FMath::RandBool();
		const float Way = FMath::RandBool() ? 1.f : -1.f, Every = bTide ? 1.9f : 1.35f;
		const float Long = bAcross ? FieldY : FieldX, Over = bAcross ? FieldX : FieldY;
		float Hole = (FMath::FRand() - .5f) * (bTide ? 1.f : 1.3f) * Long;
		for (int32 K = 0; K < Waves; ++K)
		{
			if (bTide)
			{
				Hole = FMath::Clamp(Hole + (FMath::RandBool() ? -1.f : 1.f) * (150 + FMath::FRand() * 120), -Long * .6f, Long * .6f);
			}
			else if (K)
			{
				Hole = (FMath::FRand() - .5f) * 1.3f * Long;
			}
			for (int32 S = 0; S < (bTide ? 7 : 6); ++S)
			{
				Later(K * Every + S * (bTide ? .2f : .26f), [this, bTide, bAcross, Way, Long, Over, Hole, S]
				{
					if (!Able())
					{
						return;
					}
					const float U = Way * (bTide ? -1.f + S * .33f : -.8f + S * .36f) * Over, Radius = bTide ? 56 : 43;
					for (float Q = -Long; Q <= Long; Q += bTide ? 72 : 74)
					{
						if (FMath::Abs(Q - Hole) >= (bTide ? 112 : 105))
						{
							Zone(bAcross ? FVector2D(U, Q) : FVector2D(Q, U), bTide ? 1.25f : 1.15f, Radius, bTide ? 1.5f : 1.7f);
						}
					}
				});
			}
		}
		return Waves * Every + 1.6f;
	}
	if (Move == TEXT("lastlight"))
	{
		Safe.Add({ Within(Hero + Ray(Spin(), 210), 120), 120 });
		return 7.2f;
	}
	if (Move == TEXT("burrow"))
	{
		const int32 Dives = Phase >= 3 ? 4 : 3;
		Later(.25f, [this] { Boom(At, 150); });
		for (int32 K = 0; K < Dives; ++K)
		{
			const float B = 1.f + K * 2.3f;
			Later(B, [this]
			{
				if (Able() && Casting == TEXT("burrow"))
				{
					DashFrom = At;
					DashTo = Within(HeroAt() + HeroGoing() * .5, 90);
					DashFor = 0.f;
					DashTime = .95f;
				}
			});
			Later(B + 1.f, [this, K, Dives]
			{
				if (Able() && Casting == TEXT("burrow"))
				{
					Zone(At, 1.15f, K == Dives - 1 ? 190 : 150, 2.3f);
					for (int32 I = 0; Phase >= 2 && I < 6; ++I)
					{
						Zone(At + Ray(I * UE_DOUBLE_TWO_PI / 6 + K, 270), 1.75f, 48, 1.6f);
					}
				}
			});
			Later(B + 2.15f, [this] { if (Able()) Boom(At, 200); });
		}
		return 1.5f + Dives * 2.3f;
	}
	if (Move == TEXT("brood") || Move == TEXT("clutch"))
	{
		const bool bEggs = Move == TEXT("clutch");
		const int32 Kind = bEggs ? 3 : 2;
		CallYoung(Kind, 4, bEggs ? 250 : 230);
		Later(bEggs ? 22.f : 24.f, [this, Kind, bEggs]
		{
			const int32 Left = Living(Kind);
			if (!Able() || !Left)
			{
				return;
			}
			for (FYoung& Each : Young)
			{
				if (Each.Kind == Kind && AshenCombat::IsAlive(Each.Who.Get()))
				{
					Boom(Local(Each.Who->GetActorLocation()), 70);
					Each.bBurst = true;
					Each.Who->Destroy();
				}
			}
			const double Most = AshenCombat::GetNumber(Boss, TEXT("Max HP"));
			AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Min(Most, AshenCombat::GetNumber(Boss, TEXT("Current HP")) + Most * .014 * Left));
			Tell(FString::Printf(TEXT("%s %s %d of %s young and heals."), Def->Name, bEggs ? TEXT("swallows") : TEXT("eats"), Left, bEggs ? TEXT("her") : TEXT("its")), 4.f);
		});
		return 1.6f;
	}
	if (Move == TEXT("glass"))
	{
		const int32 Waves = Phase >= 3 ? 4 : 3, Odd = FMath::RandHelper(2);
		const bool bFirst = FMath::RandBool();
		for (int32 K = 0; K < Waves; ++K)
		{
			Later(K * 2.1f, [this, K, Odd, bFirst]
			{
				if (!Able())
				{
					return;
				}
				const bool bAcross = K >= 2 ? !bFirst : bFirst;
				const float Long = bAcross ? FieldY : FieldX, Over = bAcross ? FieldX : FieldY;
				for (int32 S = -FMath::FloorToInt(Over / 196); S * 196 <= Over; ++S)
				{
					if ((FMath::Abs(S) & 1) != ((K + Odd) & 1))
					{
						continue;
					}
					for (float Q = -Long + 70; Q <= Long; Q += 192)
					{
						Zone(bAcross ? FVector2D(S * 196, Q) : FVector2D(Q, S * 196), 1.9f, 112, 1.8f);
					}
				}
			});
		}
		return Waves * 2.1f + .6f;
	}
	if (Move == TEXT("sinking") || Move == TEXT("lure"))
	{
		const bool bLamp = Move == TEXT("lure");
		Pull = bLamp ? 3.f : 3.2f;
		Zone(At, bLamp ? 4.1f : 4.3f, bLamp ? 310 : 300, 2.7f);
		if (bLamp)
		{
			Tell(TEXT("\"Come closer\""));
			for (int32 I = 0; Phase >= 2 && I < 10; ++I)
			{
				const double Angle = I * UE_DOUBLE_TWO_PI / 10 + FMath::FRand();
				Later(1.f + I * .22f, [this, Angle] { if (Able()) Zone(At + Ray(Angle, 420), 1.5f, 76, 1.4f); });
			}
			Later(4.1f, [this] { if (Able()) Boom(At, 310); });
			return 4.6f;
		}
		if (Phase >= 3)
		{
			Later(4.3f, [this]
			{
				for (int32 I = 0; Able() && I < 14; ++I)
				{
					Zone(At + Ray(I * UE_DOUBLE_TWO_PI / 14, 390), 1.4f, 80, 1.7f);
				}
			});
			return 6.f;
		}
		return 4.6f;
	}
	if (Move == TEXT("tongue"))
	{
		const int32 Count = Phase >= 3 ? 6 : 4;
		for (int32 K = 0; K < Count; ++K)
		{
			Later(.3f + K * .85f, [this] { if (Able()) Zone(Within(HeroAt() + HeroGoing() * .35, 50), .95f, 66, 1.2f); });
		}
		return Count * .85f + 1.4f;
	}
	if (Move == TEXT("frostbreath"))
	{
		BreathAt = Toward;
		BreathWay = FMath::RandBool() ? 1.f : -1.f;
		Facing = FMath::RadiansToDegrees(Toward);
		for (int32 S = 0; S < 12; ++S)
		{
			Later(S * .2f, [this, S]
			{
				if (!Able())
				{
					return;
				}
				const double Angle = BreathAt + BreathWay * (-1.1 + S * .2);
				for (float R = Bulk + 40; R < Bulk + 620; R += 88)
				{
					Zone(At + Ray(Angle, R), 1.25f, FMath::Min(96.f, 44 + (R - Bulk) * .09f), 1.6f);
				}
			});
		}
		return 4.2f;
	}
	if (Move == TEXT("snapbreath"))
	{
		// The body stays where it is and the neck does the work: three quick breaths, each at wherever they have run to, short of straight behind her.
		const int32 Count = 3 + Phase / 3;
		for (int32 K = 0; K < Count; ++K)
		{
			Later(.15f + K * 1.35f, [this]
			{
				if (!Able())
				{
					return;
				}
				const FVector2D To = HeroAt() + HeroGoing() * .25 - At;
				const double Ahead = FMath::DegreesToRadians(Facing), Off = FMath::Clamp(FMath::UnwindRadians(FMath::Atan2(To.Y, To.X) - Ahead), -2.25, 2.25);
				BreathAt = Ahead + Off;
				SnapFor = 1.45f;
				for (int32 Side = -1; Side <= 1; ++Side)
				{
					for (float Out = Bulk + 20; Out < Bulk + 700; Out += 74)
					{
						Zone(At + Ray(BreathAt + Side * .17, Out), 1.0f, FMath::Min(92.f, 38 + (Out - Bulk) * .10f), 1.5f);
					}
				}
			});
		}
		return .15f + Count * 1.35f + .3f;
	}
	if (Move == TEXT("skybreath"))
	{
		// Up, and across the whole field from rim to rim with winter pouring from her mouth; what it touches stays frozen a while.
		const int32 Passes = Phase >= 4 ? 4 : 3;
		for (int32 K = 0; K < Passes; ++K)
		{
			Later(1.6f + K * 3.1f, [this]
			{
				if (!Able() || Casting != TEXT("skybreath"))
				{
					return;
				}
				const FVector2D Through = HeroAt() + HeroGoing() * .4, Way = Ray(Spin(), 1.0), Aside(-Way.Y, Way.X);
				DashFrom = Within(Through - Way * 2600.0, 40);
				DashTo = Within(Through + Way * 2600.0, 40);
				if (FVector2D::Distance(At, DashTo) < FVector2D::Distance(At, DashFrom))
				{
					Swap(DashFrom, DashTo);
				}
				const FVector2D From = DashFrom, Along = DashTo - DashFrom, Beside = Aside * (FMath::RandBool() ? 1.0 : -1.0);
				const FVector2D Ahead(FMath::Cos(FMath::DegreesToRadians(Facing)), FMath::Sin(FMath::DegreesToRadians(Facing)));
				WheelFrom = At;
				WheelBy = Within(At + Ahead * 420.0 + (DashFrom - At) * .35, 10);
				WheelFor = 0.f;
				WheelTime = 1.12f;
				const int32 Marks = FMath::Clamp(FMath::RoundToInt(Along.Size() / 92.0), 8, 28);
				for (int32 Mark = 0; Mark <= Marks; ++Mark)
				{
					const float U = float(Mark) / Marks;
					// It weaves as it goes, so the line is not a ruler's.
					const FVector2D Spot = From + Along * U + Beside * FMath::Sin(U * UE_PI * 2.0) * 90.0;
					Zone(Spot, 1.25f + U * 1.15f, 84, 1.7f);
					if (Mark % 2 == 0)
					{
						Later(1.3f + U * 1.15f, [this, Spot] { if (Able() && Pools.Num() < 46) { Pools.Add({ Spot, 74.f, 9.f, .5f }); } });
					}
				}
				Later(1.15f, [this] { if (Able() && Casting == TEXT("skybreath")) { DashFor = 0.f; DashTime = 1.25f; } });
			});
		}
		Later(1.6f + Passes * 3.1f, [this] { if (Able()) { Zone(At, 1.2f, 215, 2.2f); } });
		return 1.6f + Passes * 3.1f + 1.35f;
	}
	if (Move == TEXT("icefall"))
	{
		const int32 Count = Phase >= 3 ? 6 : 5;
		for (int32 K = 0; K < Count; ++K)
		{
			Later(K * .75f, [this]
			{
				if (!Able())
				{
					return;
				}
				Zone(HeroAt(), 1.15f, 70, 1.25f);
				for (int32 I = 0; I < 7; ++I)
				{
					Zone(Within(FVector2D(FMath::FRandRange(-FieldX, FieldX), FMath::FRandRange(-FieldY, FieldY)), 50), 1.15f + FMath::FRand() * .4f, 62, 1.2f);
				}
			});
		}
		return Count * .75f + 1.3f;
	}
	if (Move == TEXT("buffet"))
	{
		Push = 3.4f;
		for (int32 K = 0; K < 2; ++K)
		{
			Later(.9f + K * 1.5f, [this, K]
			{
				for (int32 I = 0; Able() && I < 22; ++I)
				{
					Zone(At + Ray(I * UE_DOUBLE_TWO_PI / 22 + K * .14, Bulk + 300), 1.35f, 80, 1.5f);
				}
			});
		}
		return 4.f;
	}
	return 1.f;
}

void AAshenRaid::EndMove(FName Move)
{
	const TArray<FSafe> Places = Safe;
	Safe.Reset();
	const int32 Deep = FMath::Max(1, FloorNumber / 10);
	auto Answered = [this](const TCHAR* Word) { Tell(Word, 2.f); };

	if (Move == TEXT("menhirs") || Move == TEXT("deepfreeze"))
	{
		Boom(At, 900);
		AshenVoice::Play(this, TEXT("boom"));
		if (Places.ContainsByPredicate([this](const FSafe& Each) { return Sheltered(Each); }))
		{
			Answered(TEXT("Sheltered"));
		}
		else
		{
			Tell(Move == TEXT("menhirs") ? TEXT("The hill howls, and nothing stood between you.") : TEXT("Everything in the open freezes."));
			Share(bScouting ? .6f : .92f);
		}
	}
	else if (Move == TEXT("lastlight"))
	{
		Boom(At, 900);
		AshenVoice::Play(this, TEXT("boom"));
		if (Places.ContainsByPredicate([this](const FSafe& Each) { return FVector2D::Distance(Each.At, HeroAt()) < Each.Radius + 8; }))
		{
			Answered(TEXT("In the light"));
		}
		else
		{
			Tell(TEXT("The day comes back, burning."));
			Share(bScouting ? .6f : .92f);
		}
	}
	else if (Move == TEXT("tower"))
	{
		bool bHeld = false;
		for (const FSafe& Each : Places)
		{
			Boom(Each.At, 150);
			bHeld |= FVector2D::Distance(Each.At, HeroAt()) < Each.Radius + 6;
		}
		AshenVoice::Play(this, TEXT("boom"));
		Tell(bHeld ? TEXT("You hold the tower up.") : TEXT("The ring stood empty. You take the whole blow."));
		Share(bHeld ? .12f : .38f);
	}
	else if (Move == TEXT("seeds"))
	{
		int32 Open = 0;
		for (const FSeed& Each : Seeds)
		{
			if (!Each.bOut)
			{
				++Open;
				Boom(Each.At, 110);
			}
		}
		if (Open)
		{
			AshenVoice::Play(this, TEXT("boom"));
			Tell(FString::Printf(TEXT("%d of the seeds open."), Open), 2.5f);
			Share(FMath::Min(.2f * Open * Power / 1.5f, .9f));
		}
		Seeds.Reset();
	}
	else if (Move == TEXT("doom"))
	{
		Boom(At, 520);
		AshenVoice::Play(this, TEXT("boom"));
		Tell(TEXT("The chant is finished."));
		Share(FMath::Min(.9f, .55f + .03f * Deep) * (bScouting ? .8f : 1.f));
	}
	for (FProp& Each : Falling)
	{
		if (Each.Mesh.IsValid())
		{
			Boom(Each.At, 60);
			Each.Mesh->DestroyComponent();
		}
	}
	Falling.Reset();
	if (Move == TEXT("burrow"))
	{
		Gap = 1.2f;
	}
}
