#include "AshenKitComponent.h"

#include "AshenCombat.h"
#include "AshenHeroBody.h"
#include "AshenMonster.h"
#include "AshenSave.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// Skills that move the hero do with the whole body what their names say: a leap leaves the ground, a charge runs, a blink is
// gone from one place and there in the other, a slam comes down from a hop and a whirl goes round.

namespace
{
	bool Says(const FString& Text, std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Text.Contains(Word))
			{
				return true;
			}
		}
		return false;
	}

	/** The floor under a place, no higher than somebody could be thrown. */
	FVector FloorAt(const UWorld* World, const FVector& At, double Half)
	{
		FHitResult Under;
		const bool bFound = World->LineTraceSingleByObjectType(Under, At + FVector(0.0, 0.0, 160.0), At - FVector(0.0, 0.0, 520.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		return bFound && !Under.bStartPenetrating ? FVector(At.X, At.Y, Under.ImpactPoint.Z + Half + 3.0) : At;
	}
}

EAshenGait UAshenKitComponent::GaitOf(const FAshenTreeRow& Skill)
{
	const FString Words = Skill.DisplayName + TEXT(" ") + Skill.Description;
	if (Skill.Kind == TEXT("dash"))
	{
		const bool bTo = Skill.Numbers.FindRef(TEXT("tp")) > 0.f;
		if (Skill.Numbers.FindRef(TEXT("ch")) > 0.f)
		{
			return EAshenGait::Charge;
		}
		return Says(Words, { TEXT("Leap"), TEXT("leap"), TEXT("Pounce"), TEXT("pounce") }) ? (bTo ? EAshenGait::Leap : EAshenGait::LeapAway)
			: bTo ? EAshenGait::Blink : Says(Words, { TEXT("Updraft"), TEXT("Ride the wind") }) ? EAshenGait::Glide : Says(Words, { TEXT("Slip Away") }) ? EAshenGait::SlipAway : EAshenGait::Run;
	}
	if (Skill.Kind == TEXT("nova") && Says(Skill.DisplayName, { TEXT("Slam"), TEXT("Smash"), TEXT("Stomp"), TEXT("Quake"), TEXT("Tremor") }))
	{
		return EAshenGait::Slam;
	}
	if ((Skill.Kind == TEXT("nova") || Skill.Kind == TEXT("storm")) && Says(Words, { TEXT("spin"), TEXT("Spin"), TEXT("whirl of steel"), TEXT("Blade Whirl"), TEXT("blur of cuts"), TEXT("storm of blades"), TEXT("Whirling Blades") }))
	{
		return EAshenGait::Whirl;
	}
	if (Skill.Kind == TEXT("chain") && Says(Skill.Description, { TEXT("Dance between") }))
	{
		return EAshenGait::Dance;
	}
	return Skill.Kind == TEXT("arc") && Says(Words, { TEXT("overhead"), TEXT("Overhead"), TEXT("crush"), TEXT("Crush"), TEXT("Hammer"), TEXT("Splitter"), TEXT("splits") }) ? EAshenGait::Overhead : EAshenGait::None;
}

void UAshenKitComponent::Fly(const FVector& To, float High, float Takes, EAshenGait Gait, TFunction<void()> Land, TFunction<void()> Along)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	Flight.Gait = Gait;
	Flight.From = Hero->GetActorLocation();
	Flight.To = To;
	Flight.High = High;
	Flight.Takes = FMath::Max(Takes, 0.1f);
	Flight.Time = 0.f;
	Flight.bUp = false;
	Flight.Land = MoveTemp(Land);
	Flight.Along = MoveTemp(Along);
	const FVector Way = (To - Flight.From).GetSafeNormal2D();
	// Leaping away, one keeps one's eyes on what is being left.
	Flight.Face = Way.IsNearlyZero() ? Hero->GetActorRotation() : (Gait == EAshenGait::LeapAway ? -Way : Way).Rotation();
	Hero->SetActorRotation(Flight.Face);
	StopDrinking();
	SwingStep = INDEX_NONE;
	Flourish = -1.f;
	if (High > 0.f)
	{
		Hero->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		AshenVoice::Play(this, TEXT("swing_heavy"), 0.5f);
	}
}

void UAshenKitComponent::FlightTick(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Spinning > 0.f)
	{
		Spinning -= DeltaTime;
		Hero->SetActorRotation(FRotator(0.f, Hero->GetActorRotation().Yaw + 1180.f * DeltaTime, 0.f));
	}
	if (Flight.Time < 0.f)
	{
		return;
	}
	UCharacterMovementComponent* Legs = Hero->GetCharacterMovement();
	// A frame that took too long is not a leap that is over.
	DeltaTime = FMath::Min(DeltaTime, 0.05f);
	Flight.Time += DeltaTime;
	const float U = FMath::Min(Flight.Time / Flight.Takes, 1.f);
	const FVector Here = Hero->GetActorLocation();
	const bool bAir = Flight.High > 0.f;
	Flight.bUp |= Here.Z > Flight.From.Z + 25.0;
	const bool bDown = bAir ? U > 0.5f && Flight.bUp && Legs->IsMovingOnGround() : U >= 1.f;
	const bool bLate = Flight.Time > Flight.Takes + 0.9f;
	if (bDown || bLate)
	{
		Flight.Time = -1.f;
		Legs->Velocity = FVector::ZeroVector;
		const TFunction<void()> Land = MoveTemp(Flight.Land);
		Flight.Land = nullptr;
		Flight.Along = nullptr;
		if (bAir)
		{
			// The blow that was held up comes down with the feet.
			if (Flight.Gait == EAshenGait::Leap || Flight.Gait == EAshenGait::Slam)
			{
				Flourish = 0.3f;
				FlourishStep = 2;
			}
			AshenVoice::Play(this, TEXT("land_soft"), 0.7f);
		}
		if (Land)
		{
			Land();
		}
		return;
	}
	Hero->SetActorRotation(Flight.Face);
	// Where it should be a frame from now, and whatever speed takes it there: walls still stop it, as they would anybody.
	const float Next = FMath::Min((Flight.Time + DeltaTime) / Flight.Takes, 1.f);
	FVector Want = FMath::Lerp(Flight.From, Flight.To, Next);
	if (bAir)
	{
		Want.Z += Flight.High * 4.f * Next * (1.f - Next);
	}
	FVector Speed = ((Want - Here) / FMath::Max(DeltaTime, 0.004f)).GetClampedToMaxSize(3600.f);
	if (bAir)
	{
		if (U >= 1.f)
		{
			// Lower ground than it looked: straight down.
			Speed = FVector(0.0, 0.0, -1500.0);
		}
		if (Legs->MovementMode != MOVE_Falling && (U < 0.5f || !Flight.bUp))
		{
			Legs->SetMovementMode(MOVE_Falling);
		}
	}
	else
	{
		Speed.Z = Legs->Velocity.Z;
	}
	Legs->Velocity = Speed;
	if (Flight.Along)
	{
		Flight.Along();
	}
}

bool UAshenKitComponent::Feat(const FName Id, const FAshenTreeRow& Skill, int32 Rank, const FAshenLook& Own, const FRotator& Aim, float Damage)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const EAshenGait Gait = GaitOf(Skill);
	FlourishStep = Gait == EAshenGait::Overhead ? 2 : 0;
	if (Gait == EAshenGait::None || Gait == EAshenGait::Overhead || Flight.Time >= 0.f)
	{
		return false;
	}
	if (Gait == EAshenGait::Whirl)
	{
		// Round and round with the blade held out; what it does goes on as it would.
		Spinning = Skill.DisplayName.Contains(TEXT("Flurry")) ? 0.92f : 0.62f;
		AshenVoice::Play(this, TEXT("swing_heavy"), 0.6f);
		return false;
	}
	const FVector Here = Hero->GetActorLocation(), Way = Aim.Vector().GetSafeNormal2D();
	const double Half = Hero->GetSimpleCollisionHalfHeight();
	const FString Element = Skill.Element.IsEmpty() ? FString(TEXT("Arcane")) : Skill.Element;
	if (Gait == EAshenGait::Slam)
	{
		if (bFeatDone)
		{
			return false;
		}
		// Up first; the skill itself is let loose as the feet come down.
		Fly(Here, 135.f, 0.42f, Gait, [this, Id, Skill, Rank, Element]
		{
			bFeatDone = true;
			Cast_(Id, Skill, Rank);
			bFeatDone = false;
			FlourishStep = 2;
			Flourish = 0.3f;
			AshenVoice::Play(this, TEXT("land_") + Element, 0.8f);
			Shake(0.55f);
		});
		return true;
	}
	if (Gait == EAshenGait::Dance)
	{
		TArray<ACharacter*> Partners = AshenCombat::EnemiesNear(Hero, Here, 1000.f);
		Partners.Sort([Here](const ACharacter& A, const ACharacter& B) { return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here); });
		if (Partners.IsEmpty())
		{
			return false;
		}
		const int32 Steps = 1 + FMath::Clamp(FMath::RoundToInt(Skill.Numbers.FindRef(TEXT("jp"))), 2, 6);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			Later.Add({ Index * 0.17f, [this, Skill, Own, Damage, Index, Foe = TWeakObjectPtr<ACharacter>(Partners[Index % Partners.Num()])]
			{
				if (Foe.IsValid() && AshenCombat::IsAlive(Foe.Get()))
				{
					Appear(Foe.Get(), Own, 65.f + 130.f * Index);
					FlourishStep = Index % 3;
					Flourish = 0.16f;
					Strike(Foe.Get(), Damage * FMath::Pow(0.9f, float(Index)), Skill);
					AAshenSparks::Play(GetWorld(), Foe->GetActorLocation() + FVector(0.f, 0.f, 25.f), EAshenSpell::HitSpark, 105.f, 0.f, nullptr, &Own);
					AshenVoice::Play(this, TEXT("swing_light"), 0.6f);
				}
			} });
		}
		return true;
	}

	// The rest are ways of getting somewhere: to a foe, or a good way off.
	ACharacter* Foe = nullptr;
	double Nearest = 1150.0;
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Here, 1150.f))
	{
		const FVector Toward = Enemy->GetActorLocation() - Here;
		if (FVector::DotProduct(Way, Toward.GetSafeNormal2D()) > 0.6 && Toward.Size2D() < Nearest)
		{
			Nearest = Toward.Size2D();
			Foe = Enemy;
		}
	}
	auto Open = [&](const FVector& Off, float Far)
	{
		// As far as there is room for.
		FHitResult Wall;
		FCollisionQueryParams Not(NAME_None, false, Hero);
		const bool bWall = GetWorld()->SweepSingleByObjectType(Wall, Here, Here + Off * Far, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(30.f), Not);
		return FloorAt(GetWorld(), Here + Off * (bWall ? FMath::Max(Wall.Distance - 25.f, 0.f) : Far), Half);
	};
	switch (Gait)
	{
	case EAshenGait::Leap:
	{
		const FVector To = Foe ? FloorAt(GetWorld(), Foe->GetActorLocation() - (Foe->GetActorLocation() - Here).GetSafeNormal2D() * (105.0 + AshenCombat::Girth(Foe)), Half) : Open(Way, 700.f);
		const float Far = FVector::Dist2D(To, Here);
		const bool bMeteor = Element == TEXT("Fire");
		Burst(Here - FVector(0.f, 0.f, 60.f), Own);
		Fly(To, FMath::Clamp(Far * 0.45f, 210.f, 400.f), FMath::Clamp(Far / 1050.f, 0.56f, 0.86f), Gait, [this, Hero, Skill, Own, Damage, Element, bMeteor, Aimed = TWeakObjectPtr<ACharacter>(Foe)]
		{
			const FVector Down = Hero->GetActorLocation();
			for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Down, 260.f))
			{
				Strike(Enemy, Damage * (Enemy == Aimed.Get() ? 1.f : 0.6f), Skill);
				AshenCombat::Shove(Enemy, (Enemy->GetActorLocation() - Down).GetSafeNormal2D(), 260.f);
			}
			AAshenSparks::Play(GetWorld(), Down, bMeteor ? EAshenSpell::Strike : EAshenSpell::Nova, 260.f, 0.f, nullptr, &Own);
			Flash(Down, 260.f, Own);
			AshenVoice::Play(this, TEXT("land_") + Element, 0.9f);
			Shake(bMeteor ? 0.8f : 0.4f);
		},
		[this, Hero, Own]
		{
			// It trails its element behind it.
			if (FMath::FRand() < 0.35f)
			{
				AAshenSparks::Play(GetWorld(), Hero->GetActorLocation() - FVector(0.f, 0.f, 30.f), EAshenSpell::HitSpark, 80.f, 0.f, nullptr, &Own);
			}
		});
		return true;
	}
	case EAshenGait::LeapAway:
	case EAshenGait::SlipAway:
	{
		// Whoever is close is left standing in it.
		for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Here, 420.f))
		{
			Strike(Enemy, 0.f, Skill);
		}
		Burst(Here, Own);
		if (Gait == EAshenGait::SlipAway)
		{
			Vanish(Open(-Way, 620.f), Way.Rotation(), Own);
			return true;
		}
		Fly(Open(-Way, 620.f), 165.f, 0.52f, Gait, nullptr);
		return true;
	}
	case EAshenGait::Glide:
		Burst(Here - FVector(0.f, 0.f, 60.f), Own);
		Fly(Open(Way, 950.f), 330.f, 1.f, Gait, [this, Hero, Own] { Burst(Hero->GetActorLocation() - FVector(0.f, 0.f, 60.f), Own); });
		return true;
	case EAshenGait::Blink:
		if (Foe)
		{
			Appear(Foe, Own, 180.f);
			Flourish = 0.14f;
			Strike(Foe, Damage, Skill);
			AAshenSparks::Play(GetWorld(), Foe->GetActorLocation() + FVector(0.f, 0.f, 25.f), EAshenSpell::Slash, 120.f, 0.f, nullptr, &Own);
			if (Skill.Numbers.FindRef(TEXT("tnt")) > 0.f)
			{
				for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Foe->GetActorLocation(), 420.f))
				{
					Strike(Enemy, Enemy == Foe ? 0.f : Damage * 0.3f, Skill);
				}
			}
		}
		else
		{
			Vanish(Open(Way, 700.f), Way.Rotation(), Own);
		}
		return true;
	default:
	{
		// A charge, or a run on the wind: along the ground, and through whoever is in the way.
		const bool bCharge = Gait == EAshenGait::Charge;
		const float Far = bCharge ? 850.f : 900.f;
		TSharedRef<TSet<TWeakObjectPtr<ACharacter>>> Met = MakeShared<TSet<TWeakObjectPtr<ACharacter>>>();
		Burst(Here, Own);
		Fly(Here + Way * Far, 0.f, bCharge ? 0.46f : 0.4f, Gait, [this, Hero, Own, bCharge, Element]
		{
			if (bCharge)
			{
				Flash(Hero->GetActorLocation(), 180.f, Own);
				AshenVoice::Play(this, TEXT("land_") + Element, 0.5f);
				Flourish = 0.2f;
			}
		},
		[this, Hero, Skill, Own, Damage, bCharge, Met]
		{
			if (bCharge)
			{
				for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 165.f))
				{
					bool bKnown = false;
					Met->Add(Enemy, &bKnown);
					if (!bKnown)
					{
						Strike(Enemy, Damage, Skill);
						AAshenSparks::Play(GetWorld(), Enemy->GetActorLocation(), EAshenSpell::HitSpark, 110.f, 0.f, nullptr, &Own);
					}
				}
			}
			if (FMath::FRand() < 0.4f)
			{
				AAshenSparks::Play(GetWorld(), Hero->GetActorLocation() - FVector(0.f, 0.f, 55.f), EAshenSpell::HitSpark, 85.f, 0.f, nullptr, &Own);
			}
		});
		return true;
	}
	}
}

void UAshenKitComponent::Vanish(const FVector& To, const FRotator& Face, const FAshenLook& Own)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const FVector From = Hero->GetActorLocation();
	Burst(From, Own);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->TeleportTo(To, Face);
	Hero->SetActorRotation(Face);
	AAshenSparks::Line(GetWorld(), From, Hero->GetActorLocation(), Own);
	Burst(Hero->GetActorLocation(), Own);
}

void UAshenKitComponent::Appear(ACharacter* Foe, const FAshenLook& Own, float Round)
{
	// Beside them, behind them or before them: the first of those with room to stand.
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const FVector At = Foe->GetActorLocation(), Side = (Hero->GetActorLocation() - At).GetSafeNormal2D();
	const double Half = Hero->GetSimpleCollisionHalfHeight(), Off = 120.0 + AshenCombat::Girth(Foe);
	for (const float Turn : { Round, Round + 70.f, Round - 70.f, 0.f })
	{
		const FVector To = FloorAt(GetWorld(), At + Side.RotateAngleAxis(Turn, FVector::UpVector) * Off, Half);
		FHitResult Wall;
		if (FMath::Abs(To.Z - At.Z) < 160.0 && !GetWorld()->LineTraceSingleByObjectType(Wall, At, To, FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			Vanish(To, (At - To).GetSafeNormal2D().Rotation(), Own);
			return;
		}
	}
}

FString UAshenKitComponent::TryGait(FName Skill)
{
	const UAshenGame* Game = UAshenGame::Get(this);
	const FAshenTreeRow* Found = Game ? const_cast<UAshenGame*>(Game)->SkillTree().Find(Skill) : nullptr;
	return Found ? FString::Printf(TEXT("%s: %d"), *Found->DisplayName, static_cast<int32>(GaitOf(*Found))) : FString();
}
