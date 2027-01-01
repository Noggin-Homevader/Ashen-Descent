#include "AshenSkillActors.h"

#include "AshenFlow.h"

#include "AshenCombat.h"
#include "AshenSparks.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAshenBolt::AAshenBolt()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	Ball->SetStaticMesh(Sphere.Object);
	Ball->SetWorldScale3D(FVector(0.35f));
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCanEverAffectNavigation(false);
}

void AAshenBolt::FireAtPlayer(APawn* Shooter, const FVector& From, const FRotator& Aim, float InDamage, float InSpeed, bool bInArrow, FName Element)
{
	const FTransform At(Aim, From + Aim.Vector() * 70.f);
	AAshenBolt* Bolt = Shooter->GetWorld()->SpawnActorDeferred<AAshenBolt>(StaticClass(), At, Shooter, Shooter, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Bolt)
	{
		Bolt->bHostile = true;
		Bolt->Damage = InDamage;
		Bolt->Speed = InSpeed;
		Bolt->bArrow = bInArrow;
		Bolt->Look = FAshenLook::Of(Element.IsNone() ? FName(TEXT("Shadow")) : Element);
		Bolt->Look.Way = Aim;
		Bolt->FinishSpawning(At);
	}
}

void AAshenBolt::BeginPlay()
{
	Super::BeginPlay();
	AshenCombat::Tint(Ball, bHostile ? FLinearColor(0.45f, 0.05f, 1.f) : FLinearColor(1.f, 0.35f, 0.02f));
	SetLifeSpan(bHostile ? 2.5f : 1.5f);

	if (bArrow)
	{
		// Shaft, head and three feathers, flying point first.
		Ball->SetVisibility(false);
		Ball->SetWorldScale3D(FVector::OneVector);
		if (Range > 0.f)
		{
			SetLifeSpan(Range / FMath::Max(Speed, 1.f));
		}
		auto Part = [this](const TCHAR* Shape, const FVector& At, const FRotator& Turn, const FVector& Size, const FLinearColor& Colour)
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
			Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
			Piece->SetupAttachment(Ball);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCanEverAffectNavigation(false);
			Piece->RegisterComponent();
			Piece->SetRelativeLocationAndRotation(At, Turn);
			Piece->SetRelativeScale3D(Size);
			AshenCombat::Tint(Piece, Colour);
		};
		const FRotator Point(-90.f, 0.f, 0.f);
		Part(TEXT("Cylinder"), FVector::ZeroVector, Point, FVector(0.013f, 0.013f, 0.68f), FLinearColor(0.32f, 0.2f, 0.09f));
		Part(TEXT("Cone"), FVector(37.f, 0.f, 0.f), Point, FVector(0.04f, 0.04f, 0.08f), FLinearColor(0.55f, 0.58f, 0.62f));
		for (int32 Side = 0; Side < 3; ++Side)
		{
			const FRotator Turn(0.f, 0.f, 120.f * Side);
			Part(TEXT("Cube"), FVector(-27.f, 0.f, 0.f) + Turn.RotateVector(FVector(0.f, 0.f, 2.f)), Turn, FVector(0.12f, 0.004f, 0.035f), bHostile ? FLinearColor(0.25f, 0.04f, 0.03f) : FLinearColor(0.75f, 0.7f, 0.58f));
		}
		return;
	}
	if (bCast || bHostile)
	{
		Ball->SetWorldScale3D(FVector(0.12f));
		Ball->SetVisibility(!AshenFlow::Ready());
		AshenCombat::Tint(Ball, Look.Main);
		if (Range > 0.f)
		{
			SetLifeSpan(Range / FMath::Max(Speed, 1.f));
		}
		Trail = AAshenSparks::Play(GetWorld(), GetActorLocation(), EAshenSpell::ShotTrail, 0.f, 3.f, this, &Look);
		return;
	}
	Trail = AAshenSparks::Play(GetWorld(), GetActorLocation(), EAshenSpell::FireTrail, 0.f, 2.f, this);
}

void AAshenBolt::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Trail))
	{
		Trail->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Trail->Stop();
	}
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		AAshenSparks::Play(GetWorld(), GetActorLocation(), bArrow ? EAshenSpell::HitSpark : EAshenSpell::ShotBurst, 0.f, 0.f, nullptr, &Look);
	}
	Super::EndPlay(EndPlayReason);
}

void AAshenBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FVector From = GetActorLocation();
	const FVector To = From + GetActorForwardVector() * Speed * DeltaSeconds;

	// Walls and pillars stop the bolt.
	FHitResult Hit;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	const bool bWall = GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Query)
		|| GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldDynamic), Query);

	if (bHostile)
	{
		ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		if (AshenCombat::IsAlive(Player) && AshenCombat::Miss(Player, From, To) < 24.f)
		{
			AshenCombat::Hurt(Player, Damage, GetInstigator());
			Destroy();
			return;
		}
	}

	for (ACharacter* Enemy : bHostile ? TArray<ACharacter*>() : AshenCombat::EnemiesNear(GetInstigator(), To, 0.f))
	{
		// Anywhere along this frame's flight counts, so that a slow frame cannot skip past an enemy.
		if (!Struck.Contains(Enemy) && AshenCombat::Miss(Enemy, From, To) < 42.f)
		{
			Struck.Add(Enemy);
			if (OnHit)
			{
				OnHit(Enemy);
			}
			else
			{
				AshenCombat::Damage(Enemy, Damage, GetInstigator());
			}
			if (Knockback > 0.f)
			{
				AshenCombat::Shove(Enemy, GetActorForwardVector(), Knockback);
			}
			if (!bPierce)
			{
				Destroy();
				return;
			}
		}
	}

	if (bWall)
	{
		Destroy();
		return;
	}
	SetActorLocation(To);
}

AAshenZone::AAshenZone()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	RootComponent = Disc;
	Disc->SetStaticMesh(Cylinder.Object);
	Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disc->SetCanEverAffectNavigation(false);
	Disc->SetCastShadow(false);
}

void AAshenZone::Setup(float InRadius, float InDamage, float InInterval, float Duration, const FLinearColor& Color)
{
	Radius = InRadius;
	Damage = InDamage;
	Interval = InInterval;
	SetActorScale3D(FVector(Radius / 50.f, Radius / 50.f, 0.03f));
	AshenCombat::Tint(Disc, Color);
	SetLifeSpan(Duration);
}

void AAshenZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Damage <= 0.f)
	{
		return;
	}
	UntilNext -= DeltaSeconds;
	if (UntilNext > 0.f)
	{
		return;
	}
	UntilNext = Interval;
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(GetInstigator(), GetActorLocation(), Radius))
	{
		AshenCombat::Damage(Enemy, Damage, GetInstigator());
	}
}
