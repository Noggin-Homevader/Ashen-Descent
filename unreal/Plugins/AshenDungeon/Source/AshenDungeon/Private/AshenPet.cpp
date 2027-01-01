#include "AshenPet.h"
#include "AshenFloor.h"
#include "AshenThreat.h"
#include "AshenKitComponent.h"
#include "AshenVoice.h"
#include "AshenMonster.h"
#include "AshenMeter.h"

#include "AshenCombat.h"
#include "AshenData.h"
#include "AshenModels.h"
#include "AshenSave.h"
#include "AshenSigil.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "AshenMonsterBody.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AAshenPet::AAshenPet()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(TEXT("AshenAlly"));
	GetCapsuleComponent()->InitCapsuleSize(34.f, 40.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationYaw = false;
}

void AAshenPet::Setup(FName InKind, const TCHAR* Model, const FString& Called)
{
	Kind = InKind;
	const FAshenPetRow Pet = AshenData::Row<FAshenPetRow>(TEXT("DT_Pets"), Kind);
	const FAshenMonsterRow Stats = AshenData::Row<FAshenMonsterRow>(TEXT("DT_Monsters"), Pet.Monster);
	Damage = FMath::Max(Stats.DamageScale, 0.5f);
	AttackEvery = FMath::Max(Stats.AttackRate, 0.3f);
	GetCharacterMovement()->MaxWalkSpeed = FMath::Clamp(Stats.Speed * 4.f, 420.f, 760.f);

	if (UAshenGame* Game = UAshenGame::Get(this); Game && Called.IsEmpty())
	{
		// Raised by its level, its bond and what it wears.
		float Harder = 1.f, Tougher = 1.f, Faster = 1.f;
		Game->PetPower(Harder, Tougher, Faster);
		Damage *= Harder;
		Hardy = FMath::Max(Tougher, 0.5f);
		Mends = Game->PetMend();
		// The deeper it goes, the more the blood stirs in it.
		if (const AAshenFloor* Below = Cast<AAshenFloor>(UGameplayStatics::GetActorOfClass(this, AAshenFloor::StaticClass())))
		{
			const float Stirred = 1.f + FMath::Min(0.6f, 0.01f * Below->FloorNumber);
			Damage *= Stirred;
			Hardy *= Stirred;
		}
		GetCharacterMovement()->MaxWalkSpeed *= Faster;
	}

	const FLinearColor Coat = Kind == TEXT("wolf") ? FLinearColor(0.16f, 0.15f, 0.14f)
		: Kind == TEXT("bear") ? FLinearColor(0.09f, 0.04f, 0.015f)
		: Kind == TEXT("lynx") ? FLinearColor(0.45f, 0.24f, 0.06f)
		: FLinearColor(0.2f, 0.28f, 0.16f);
	const float Size = Kind == TEXT("bear") ? 1.35f : Kind == TEXT("lynx") ? 0.85f : Kind == TEXT("abom") ? 1.5f : 1.f;

	// The wolf and bear move like their wild kin; the lynx goes on the wolf's bones.
	const TCHAR* File = Kind == TEXT("wolf") ? TEXT("wolf") : Kind == TEXT("bear") ? TEXT("bear") : Kind == TEXT("lynx") ? TEXT("lynx") : Kind == TEXT("abom") ? TEXT("abom2") : nullptr;
	static int32 Counted = 0;
	Order = ++Counted;
	bCalled = !Called.IsEmpty();
	const bool bAbomination = Kind == TEXT("abom") && !Model;
	Girth = bAbomination ? 105.f : Kind == TEXT("bear") ? 95.f : FCString::Strcmp(Model ? Model : TEXT(""), TEXT("golem")) == 0 ? 100.f : 62.f;
	const float Feet = bAbomination ? -60.f : -40.f;
	if (bAbomination)
	{
		GetCapsuleComponent()->SetCapsuleSize(56.f, 60.f);
	}
	if (Model)
	{
		File = Model;
	}
	UAshenMonsterBody* Body = NewObject<UAshenMonsterBody>(this);
	Body->RegisterComponent();
	// The Abomination stands half as tall again as his master, as he does in Ashen Descent.
	const float Stature = bAbomination ? 1.5f : 1.f;
	const bool bMoves = Body->Wear(GetCapsuleComponent(), File, Feet, Stature) != nullptr;
	if (!bMoves)
	{
		Body->DestroyComponent();
	}
	if (bMoves && bAbomination)
	{
		if (UAshenGame* Game = UAshenGame::Get(this))
		{
			Body->Patchwork(Game->Hero().Grafts);
		}
	}
	const bool bModel = bMoves || !AshenModels::Wear(GetCapsuleComponent(), File, -40.f, 1.f).IsEmpty();
	auto Part = [this, Size, bModel](const TCHAR* Shape, const FVector& At, const FVector& Scale, const FLinearColor& Color)
	{
		if (bModel)
		{
			return;
		}
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
		Mesh->SetupAttachment(GetCapsuleComponent());
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		Mesh->SetRelativeLocation(FVector(At.X * Size, At.Y * Size, -40.f + At.Z * Size));
		Mesh->SetRelativeScale3D(Scale * Size);
		AshenCombat::Tint(Mesh, Color);
	};
	Part(TEXT("Cube"), FVector(0.f, 0.f, 45.f), FVector(0.85f, 0.42f, 0.4f), Coat);
	Part(TEXT("Cube"), FVector(52.f, 0.f, 68.f), FVector(0.34f, 0.32f, 0.3f), Coat);
	Part(TEXT("Cube"), FVector(73.f, 0.f, 62.f), FVector(0.18f, 0.18f, 0.14f), Coat * 0.6f);
	Part(TEXT("Cube"), FVector(-52.f, 0.f, 58.f), FVector(0.36f, 0.09f, 0.09f), Coat);
	for (const float Side : { -13.f, 13.f })
	{
		Part(TEXT("Cone"), FVector(48.f, Side, 88.f), FVector(0.1f, 0.1f, 0.16f), Coat);
		Part(TEXT("Sphere"), FVector(68.f, Side * 0.6f, 74.f), FVector(0.06f), FLinearColor(1.f, 0.7f, 0.05f));
		Part(TEXT("Cylinder"), FVector(30.f, Side, 14.f), FVector(0.13f, 0.13f, 0.3f), Coat);
		Part(TEXT("Cylinder"), FVector(-30.f, Side, 14.f), FVector(0.13f, 0.13f, 0.3f), Coat);
	}

	UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
	Label->SetupAttachment(GetCapsuleComponent());
	Label->SetUsingAbsoluteRotation(true);
	Name3D = Label;
	Label->RegisterComponent();
	Label->SetRelativeLocation(FVector(0.f, 0.f, Feet + (bAbomination ? 292.f : Model ? 205.f : 115.f * Size)));
	CalledName = Called.IsEmpty() ? Pet.DisplayName : Called;
	Label->SetText(FText::FromString(CalledName));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(13.f);
	Label->SetTextRenderColor(FColor(140, 230, 140));
}

float AAshenPet::Provokes() const
{
	// Bears, golems and the like are bred to be hit.
	return Kind == TEXT("bear") || Kind == TEXT("abom") ? 2.6f : Trade == TEXT("draw") ? 3.f : Trade == TEXT("mend") || Trade == TEXT("cast") || Trade == TEXT("shoot") ? 0.6f : 1.1f;
}

void AAshenPet::Wound(float Hard, bool bWeakly)
{
	if (Down > 0.f)
	{
		return;
	}
	const float Blows = (Kind == TEXT("bear") ? 26.f : Kind == TEXT("abom") || Trade == TEXT("draw") ? 24.f : bCalled ? 9.f : 14.f) * Hardy;
	Health -= Hard * (bWeakly ? 0.75f : 1.f) / Blows;
	Unhurt = 0.f;
	AAshenSparks::Play(GetWorld(), GetActorLocation(), EAshenSpell::HitSpark, 60.f);
	if (Health > 0.f)
	{
		return;
	}
	if (bCalled)
	{
		AAshenSparks::Play(GetWorld(), GetActorLocation(), EAshenSpell::ShotBurst, 0.f, 0.f);
		Destroy();
		return;
	}
	Health = 0.f;
	Down = 12.f;
	GetCharacterMovement()->StopMovementImmediately();
	SetActorScale3D(FVector(1.f, 1.f, 0.55f));
	if (UAshenKitComponent* Kit = UGameplayStatics::GetPlayerPawn(this, 0) ? UGameplayStatics::GetPlayerPawn(this, 0)->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->Say(CalledName + TEXT(" is worn out, and needs a moment"));
	}
}

void AAshenPet::Guise(FName Called, FName Element)
{
	UAshenMonsterBody* Body = FindComponentByClass<UAshenMonsterBody>();
	if (!Body)
	{
		return;
	}
	Body->bTrails = true;
	Magic = Element;
	const FLinearColor Light = FAshenLook::Of(Element).Main;
	const FString Is = Called.ToString();
	float Size = 1.f;
	auto Bear = [Body](const TCHAR* Weapon, bool bLeft, bool bUpright, bool bShield) { Body->Arm(Weapon, bLeft, bUpright, bShield); };
	if (Is == TEXT("treant")) { Body->Husk(TEXT("treant"), Light); Size = 1.12f; }
	else if (Is == TEXT("felem")) { Body->Husk(TEXT("elem"), Light); Size = 1.02f; }
	else if (UAshenGame* Mine = UAshenGame::Get(this); Is == TEXT("guardian") && Mine && Mine->Hero().HeroClass == TEXT("Shaman"))
	{
		// The Shaman's is no angel: a suit of armour with nothing in it but light, that draws every eye.
		Body->Suit(Light);
		Bear(TEXT("sw10"), false, false, false);
		Trade = TEXT("draw");
		Size = 1.18f;
	}
	else if (Is == TEXT("guardian"))
	{
		Body->Steep(FMath::Lerp(FLinearColor(2.2f, 2.2f, 2.2f), Light * 3.f, 0.35f));
		Body->Hang(TEXT("guard_wings"), TEXT("torso"), Light);
		Bear(TEXT("sw10"), false, false, true);
		Size = 1.1f;
	}
	else if (Is == TEXT("decoy") || Is == TEXT("clone"))
	{
		Body->Steep(Element == TEXT("Shadow") ? FLinearColor(0.12f, 0.06f, 0.2f) : FLinearColor(0.7f, 1.2f, 1.1f));
		Bear(TEXT("dg3"), false, false, false);
		Trade = Is == TEXT("decoy") ? FName(TEXT("draw")) : FName();
	}
	else if (Is == TEXT("wolf"))
	{
		if (Element != TEXT("Nature")) { Body->Steep(Light * 1.9f); }
	}
	else if (Is == TEXT("skmage")) { Bear(TEXT("sk1"), false, true, false); Trade = TEXT("cast"); }
	else if (Is == TEXT("skarch")) { Bear(TEXT("sb1"), true, true, false); Trade = TEXT("shoot"); }
	else if (Is == TEXT("skdead")) { Bear(TEXT("lb3"), true, true, false); Trade = TEXT("shoot"); Size = 1.1f; }
	else if (Is == TEXT("skpriest") || Is == TEXT("skhigh")) { Bear(TEXT("st6"), false, true, false); Trade = TEXT("mend"); Size = Is == TEXT("skhigh") ? 1.15f : 1.f; }
	else if (Is == TEXT("skwarden")) { Bear(TEXT("sp4"), false, false, true); Trade = TEXT("ward"); Size = 1.08f; }
	else if (Is == TEXT("skbulwark")) { Bear(TEXT("mc3"), false, false, true); Size = 1.18f; Trade = TEXT("draw"); }
	else if (Is == TEXT("skfort")) { Bear(TEXT("gm1"), false, false, false); Size = 1.55f; Trade = TEXT("draw"); }
	else if (Is == TEXT("skreaver")) { Bear(TEXT("ax4"), false, false, false); GetCharacterMovement()->MaxWalkSpeed *= 1.25f; }
	else if (Is.StartsWith(TEXT("sk"))) { Bear(FMath::RandBool() ? TEXT("sw3") : TEXT("ax2"), false, false, FMath::RandBool()); }
	if (Is.StartsWith(TEXT("sk")) && Element != TEXT("Death"))
	{
		Body->Steep(FMath::Lerp(FLinearColor(1.f, 1.f, 1.f), Light * 1.6f, 0.5f));
	}
	if (Size != 1.f)
	{
		SetActorScale3D(FVector(Size));
	}
}

void AAshenPet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0); Camera && Name3D)
	{
		Name3D->SetWorldRotation(FRotator(0.f, Camera->GetCameraRotation().Yaw + 180.f, 0.f));
	}

	ACharacter* Master = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Master)
	{
		return;
	}
	UntilBite -= DeltaSeconds;
	Unhurt += DeltaSeconds;
	if (Down > 0.f)
	{
		// Worn out: it lies where it is until it has its breath back.
		Down -= DeltaSeconds;
		if (Down <= 0.f)
		{
			Health = 0.6f;
			SetActorScale3D(FVector(1.f));
			const FAshenLook Look = FAshenLook::Of(TEXT("Nature"));
			AAshenSparks::Play(GetWorld(), GetActorLocation(), EAshenSpell::Heal, 70.f, 0.8f, this, &Look);
		}
		return;
	}
	Health = FMath::Min(1.f, Health + Mends * DeltaSeconds);
	Health = Unhurt > 5.f ? FMath::Min(1.f, Health + 0.06f * DeltaSeconds) : Health;

	// Left behind, or fallen down a pit.
	if (FVector::Dist2D(GetActorLocation(), Master->GetActorLocation()) > 1500.f || GetActorLocation().Z < Master->GetActorLocation().Z - 300.f)
	{
		const int32 Mine = PlaceInCompany();
		SetActorLocation(Master->GetActorLocation() + Master->GetActorRotation().RotateVector(FVector(40.0 - 90.0 * (Mine / 2), Mine % 2 ? -180.0 : 180.0, 20.0)), false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}

	// The company turns with the hero's walking, not with every glance.
	const FVector Going = Master->GetVelocity();
	if (!bHeading)
	{
		bHeading = true;
		Heading = Master->GetActorRotation().Yaw;
	}
	if (Going.Size2D() > 90.f)
	{
		Heading = FMath::FixedTurn(Heading, Going.Rotation().Yaw, 150.f * DeltaSeconds);
	}

	ACharacter* Prey = nullptr;
	float Nearest = 800.f;
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Master, Master->GetActorLocation(), 800.f))
	{
		// Not through walls.
		FHitResult Hit;
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(this);
		if (GetWorld()->LineTraceSingleByObjectType(Hit, GetActorLocation(), Enemy->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			continue;
		}
		const float Distance = GetDistanceTo(Enemy);
		if (Distance < Nearest)
		{
			Nearest = Distance;
			Prey = Enemy;
		}
	}

	const FVector Room = ElbowRoom();
	if (!Prey)
	{
		// To its own place behind the hero and to one side, never between them and the camera; the called ones further out.
		static const FVector2D Places[] = { { -240.0, 275.0 }, { -240.0, -275.0 }, { -50.0, 430.0 }, { -50.0, -430.0 }, { -330.0, 500.0 }, { -330.0, -500.0 }, { -130.0, 640.0 }, { -130.0, -640.0 },
			{ -420.0, 700.0 } };
		const FVector2D Mine = Places[FMath::Min(PlaceInCompany(), static_cast<int32>(UE_ARRAY_COUNT(Places)) - 1)];
		FVector Spot = Master->GetActorLocation() + FRotator(0.f, Heading, 0.f).RotateVector(FVector(Mine.X, Mine.Y, 0.0));
		FHitResult Wall;
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(this);
		Query.AddIgnoredActor(Master);
		if (GetWorld()->LineTraceSingleByObjectType(Wall, Master->GetActorLocation(), Spot, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			Spot = Wall.ImpactPoint + (Master->GetActorLocation() - Wall.ImpactPoint).GetSafeNormal2D() * (Girth * 0.7f);
		}
		const FVector Way = Spot - GetActorLocation();
		const float Far = Way.Size2D();
		bSettled = bSettled ? Far < 150.f : Far < 40.f;
		// Out of the hero's own way as well.
		const FVector Off = GetActorLocation() - Master->GetActorLocation();
		const float Near = Off.Size2D();
		const FVector Aside = Near < Girth + 45.f ? Off.GetSafeNormal2D() * (1.f - Near / (Girth + 45.f)) * 2.f : FVector::ZeroVector;
		FVector Wish = Room + Aside;
		if (!bSettled)
		{
			Wish += Way.GetSafeNormal2D() * FMath::Clamp(Far / 120.f, 0.35f, 1.f);
		}
		if (Wish.Size2D() > 0.12f)
		{
			AddMovementInput(Wish.GetClampedToMaxSize2D(1.f));
		}
		else if (bSettled)
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Heading, 0.f), DeltaSeconds, 2.5f));
		}
		return;
	}
	bSettled = false;
	AshenThreat::FDoes Acts(this);
	Talents(Prey, Master, DeltaSeconds);
	const FVector Toward = Prey->GetActorLocation() - GetActorLocation();
	UntilMend -= DeltaSeconds;
	if ((Trade == TEXT("mend") || Trade == TEXT("ward")) && UntilMend <= 0.f)
	{
		// Priests and wardens look to their master as well as to the fight.
		UntilMend = 4.f;
		const double Now = AshenCombat::GetNumber(Master, TEXT("Current HP")), Most = AshenCombat::GetNumber(Master, TEXT("Max HP"), 1.0);
		if (AshenCombat::IsAlive(Master) && Now < Most)
		{
			const FAshenLook Look = FAshenLook::Of(Magic);
			AAshenSigil::Cast(this, TEXT("heal"), Magic, TEXT("mend"), 0, 0.8f, GetActorRotation());
			AshenCombat::SetNumber(Master, TEXT("Current HP"), FMath::Min(Most, Now + Most * 0.05));
			AAshenSparks::Play(GetWorld(), Master->GetActorLocation(), EAshenSpell::Heal, 70.f, 0.8f, Master, &Look);
		}
	}
	const bool bAfar = Trade == TEXT("cast") || Trade == TEXT("shoot") || Trade == TEXT("mend");
	if (bAfar && Toward.Size2D() < 760.f)
	{
		SetActorRotation(Toward.GetSafeNormal2D().Rotation());
		if (UntilBite <= 0.f)
		{
			UntilBite = AttackEvery * 1.6f;
			++Bites;
			if (UAshenMonsterBody* Body = FindComponentByClass<UAshenMonsterBody>())
			{
				Body->Strike();
			}
			const FTransform At(Toward.Rotation(), GetActorLocation() + Toward.GetSafeNormal() * 60.f + FVector(0.f, 0.f, 30.f));
			if (AAshenBolt* Bolt = GetWorld()->SpawnActorDeferred<AAshenBolt>(AAshenBolt::StaticClass(), At, Master, Master, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Bolt->bCast = Trade != TEXT("shoot");
				Bolt->bArrow = Trade == TEXT("shoot");
				Bolt->Look = FAshenLook::Of(Magic);
				Bolt->Damage = Damage;
				Bolt->Speed = Trade == TEXT("shoot") ? 2200.f : 1300.f;
				Bolt->Range = 1400.f;
				Bolt->FinishSpawning(At);
			}
		}
		return;
	}
	if (Toward.Size2D() > 95.f + Girth * 0.6f)
	{
		AddMovementInput((Toward.GetSafeNormal2D() + Room).GetClampedToMaxSize2D(1.f));
	}
	else if (Prey && UntilBite <= 0.f)
	{
		UntilBite = AttackEvery;
		++Bites;
		if (UAshenMonsterBody* Body = FindComponentByClass<UAshenMonsterBody>())
		{
			Body->Strike();
		}
		SetActorRotation(Toward.GetSafeNormal2D().Rotation());
		FAshenCause By(TEXT("Companion"), TEXT("Nature"));
		AshenThreat::FDoes Mine(this);
		AshenCombat::Damage(Prey, Damage, Master);
	}
}

int32 AAshenPet::PlaceInCompany() const
{
	int32 Before = 0;
	for (TActorIterator<AAshenPet> Each(GetWorld()); Each; ++Each)
	{
		if (*Each != this && (Each->bCalled != bCalled ? !Each->bCalled : Each->Order < Order))
		{
			++Before;
		}
	}
	return Before;
}

FVector AAshenPet::ElbowRoom() const
{
	FVector Push = FVector::ZeroVector;
	for (TActorIterator<AAshenPet> Each(GetWorld()); Each; ++Each)
	{
		if (*Each == this)
		{
			continue;
		}
		FVector Off = GetActorLocation() - Each->GetActorLocation();
		const float Need = Girth + Each->Girth;
		const float Apart = Off.Size2D();
		if (Apart < Need)
		{
			// Two on the very same spot part to either side.
			Off = Apart > 1.f ? Off.GetSafeNormal2D() : FRotator(0.f, Order * 137.5f, 0.f).Vector();
			Push += Off * (1.f - Apart / Need) * 1.8f;
		}
	}
	return Push;
}

void AAshenPet::Talents(ACharacter* Prey, ACharacter* Master, float DeltaSeconds)
{
	for (float& Each : Rest)
	{
		Each -= DeltaSeconds;
	}
	Fierce -= DeltaSeconds;
	UAshenMonsterComponent* Foe = Prey ? Prey->FindComponentByClass<UAshenMonsterComponent>() : nullptr;
	UAshenKitComponent* Kit = Master ? Master->FindComponentByClass<UAshenKitComponent>() : nullptr;
	const bool bWolf = Kind == TEXT("wolf"), bBear = Kind == TEXT("bear"), bLynx = Kind == TEXT("lynx");
	if (!Prey || !Kit || !(bWolf || bBear || bLynx))
	{
		return;
	}
	const FVector Off = Prey->GetActorLocation() - GetActorLocation();
	const float Far = Off.Size2D(), Close = 150.f + Girth * 0.6f + AshenCombat::Girth(Prey);
	const double Clock = GetWorld()->GetTimeSeconds();
	auto Call = [&](const TCHAR* Name, const TCHAR* Element, float Round)
	{
		const FAshenLook Look = FAshenLook::Of(Element);
		FAshenMeter::Of().Word(GetActorLocation() + FVector(0.f, 0.f, 90.f), Name, FMath::Lerp(Look.Main, FLinearColor::White, 0.4f), Clock, 13.f);
		AAshenSparks::Play(GetWorld(), GetActorLocation(), Round > 0.f ? EAshenSpell::Nova : EAshenSpell::HitSpark, Round, 0.f, nullptr, &Look);
	};
	auto Maul = [&](const TCHAR* Name, float Times)
	{
		if (UAshenMonsterBody* Body = FindComponentByClass<UAshenMonsterBody>())
		{
			Body->Strike();
		}
		SetActorRotation(Off.GetSafeNormal2D().Rotation());
		FAshenCause By(Name, TEXT("Nature"));
		AshenCombat::Damage(Prey, Damage * Times, Master);
	};
	auto Near = [&](float Round, TFunctionRef<void(UAshenMonsterComponent&)> Do)
	{
		for (ACharacter* Each : AshenCombat::EnemiesNear(Master, GetActorLocation(), Round))
		{
			if (UAshenMonsterComponent* Who = Each->FindComponentByClass<UAshenMonsterComponent>())
			{
				Do(*Who);
			}
		}
	};
	const double Now = AshenCombat::GetNumber(this, TEXT("Current HP"), 1.0), Most = AshenCombat::GetNumber(this, TEXT("Max HP"), 1.0);
	if (bWolf)
	{
		if (Rest[0] <= 0.f && Far < Close)
		{
			Rest[0] = 6.f;
			Call(TEXT("Rending Bite"), TEXT("Blade"), 0.f);
			Maul(TEXT("Rending Bite"), 2.2f);
			if (Foe) { Foe->Slow = FMath::Max(Foe->Slow, 2.f); }
		}
		else if (Rest[1] <= 0.f && Far < 900.f)
		{
			Rest[1] = 20.f;
			Call(TEXT("Hunting Howl"), TEXT("Primal"), 260.f);
			AshenVoice::PlayAt(this, TEXT("v_beast_call"), GetActorLocation(), 0.9f);
			Kit->Bless(TEXT("dmg"), 20.f, 8.f);
			Fierce = 8.f;
		}
		else if (Rest[2] <= 0.f && Far < Close && Foe)
		{
			Rest[2] = 12.f;
			Foe->Slow = FMath::Max(Foe->Slow, 3.f);
			Call(TEXT("Hamstring"), TEXT("Wind"), 0.f);
		}
	}
	else if (bBear)
	{
		if (Rest[0] <= 0.f && Far < Close)
		{
			Rest[0] = 7.f;
			Call(TEXT("Maul"), TEXT("Primal"), 0.f);
			Maul(TEXT("Maul"), 2.6f);
			if (Foe) { Foe->Stun = FMath::Max(Foe->Stun, 0.9f); }
		}
		else if (Rest[1] <= 0.f && Far < 500.f)
		{
			// They turn on the bear for a while, and leave its master be.
			Rest[1] = 14.f;
			Call(TEXT("Taunting Roar"), TEXT("Earth"), 420.f);
			AshenVoice::PlayAt(this, TEXT("v_big_call"), GetActorLocation(), 0.9f);
			Near(600.f, [this](UAshenMonsterComponent& Who) { Who.Taunt(this, 4.f); Who.Slow = FMath::Max(Who.Slow, 1.2f); });
		}
		else if (Rest[2] <= 0.f && Now < Most * 0.5)
		{
			Rest[2] = 20.f;
			AshenCombat::SetNumber(this, TEXT("Current HP"), FMath::Min(Most, Now + Most * 0.25));
			Call(TEXT("Thick Hide"), TEXT("Earth"), 90.f);
		}
	}
	else
	{
		if (Rest[0] <= 0.f && Far < 830.f && Far > 160.f && !GetCharacterMovement()->IsFalling())
		{
			Rest[0] = 8.f;
			Call(TEXT("Pounce"), TEXT("Primal"), 0.f);
			LaunchCharacter(Off.GetSafeNormal2D() * FMath::Max(Far - Close * 0.7f, 60.f) / 0.45f + FVector(0.f, 0.f, 220.f), true, true);
			Maul(TEXT("Pounce"), Unseen > 0.f ? 4.5f : 3.f);
			Unseen = 0.f;
		}
		else if (Rest[1] <= 0.f && Far < 450.f)
		{
			Rest[1] = 16.f;
			Call(TEXT("Snarl"), TEXT("Shadow"), 320.f);
			Near(480.f, [](UAshenMonsterComponent& Who) { Who.Weak = FMath::Max(Who.Weak, 4.f); });
		}
		else if (Rest[2] <= 0.f && Now < Most * 0.4)
		{
			Rest[2] = 25.f;
			Unseen = 1.f;
			Rest[0] = 1.2f;
			AshenCombat::SetNumber(this, TEXT("Current HP"), FMath::Min(Most, Now + Most * 0.2));
			Call(TEXT("Vanish"), TEXT("Shadow"), 80.f);
		}
	}
}
