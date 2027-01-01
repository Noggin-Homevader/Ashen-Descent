#include "AshenAura.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** The web game's element numbers and its two colours for each. */
	struct FAshenTint
	{
		const TCHAR* Name;
		int32 Number;
		uint32 First;
		uint32 Second;
	};
	const FAshenTint Tints[] = {
		{ TEXT("Fire"), 0, 0xff6a2a, 0xffd23a }, { TEXT("Ice"), 1, 0x8fe3ff, 0xffffff }, { TEXT("Water"), 2, 0x2f8cff, 0xa8ecff },
		{ TEXT("Lightning"), 3, 0xffee55, 0xffffff }, { TEXT("Earth"), 4, 0xb08a54, 0x6a4a24 }, { TEXT("Wind"), 5, 0xbfeee0, 0xffffff },
		{ TEXT("Blade"), 6, 0xe8e8e8, 0x99aabb }, { TEXT("Arcane"), 7, 0x6ab0ff, 0xc58cf0 }, { TEXT("Shadow"), 8, 0x6a3a9a, 0x9be39b },
		{ TEXT("Primal"), 9, 0xff7a2a, 0xffd23a }, { TEXT("Holy"), 10, 0xffe9a0, 0xffffff }, { TEXT("Nature"), 11, 0x8bd17c, 0x4a8a3a },
		{ TEXT("Death"), 12, 0xb06ae0, 0x7aff9a },
	};

	// The shaders work in screen colours, as the web game does.
	FLinearColor Raw(uint32 Value)
	{
		return FLinearColor(((Value >> 16) & 255) / 255.f, ((Value >> 8) & 255) / 255.f, (Value & 255) / 255.f);
	}
}

AAshenAura::AAshenAura()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Skin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Skin"));
	Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skin->SetCanEverAffectNavigation(false);
	Skin->SetCastShadow(false);
	RootComponent = Skin;
}

AAshenAura* AAshenAura::Make(AActor* Around, const TCHAR* Shape, const TCHAR* Material, const FVector& Scale, float Lift, float Duration)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Materials/%s.%s"), Material, Material));
	if (!Around || !Mesh || !Base)
	{
		return nullptr;
	}
	AAshenAura* Aura = Around->GetWorld()->SpawnActor<AAshenAura>(Around->GetActorLocation() + FVector(0.f, 0.f, Lift), FRotator::ZeroRotator);
	if (!Aura)
	{
		return nullptr;
	}
	Aura->Followed = Around;
	Aura->Raise = Lift;
	Aura->Size = Scale;
	Aura->Lasts = Duration;
	Aura->Skin->SetStaticMesh(Mesh);
	Aura->Look = UMaterialInstanceDynamic::Create(Base, Aura);
	Aura->Skin->SetMaterial(0, Aura->Look);
	Aura->SetActorScale3D(Scale);
	Aura->Look->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 6.f));
	return Aura;
}

void AAshenAura::Paint(FName Element)
{
	const FAshenTint* Tint = &Tints[7];
	for (const FAshenTint& Each : Tints)
	{
		if (Element == Each.Name)
		{
			Tint = &Each;
		}
	}
	Look->SetScalarParameterValue(TEXT("Element"), Tint->Number);
	Look->SetVectorParameterValue(TEXT("ColorA"), Raw(Tint->First));
	Look->SetVectorParameterValue(TEXT("ColorB"), Raw(Tint->Second));
}

AAshenAura* AAshenAura::Ward(AActor* Around, FName Element, float Duration)
{
	// Around the whole hero: 1.5 m across and 2.3 m tall.
	AAshenAura* Aura = Make(Around, TEXT("Sphere"), TEXT("M_AshenWard"), FVector(1.55f, 1.55f, 2.3f), 5.f, Duration);
	if (Aura)
	{
		Aura->Paint(Element);
	}
	return Aura;
}

AAshenAura* AAshenAura::Dome(AActor* Around, FName Element, float Duration)
{
	AAshenAura* Aura = Make(Around, TEXT("Sphere"), TEXT("M_AshenWard"), FVector(5.f, 5.f, 4.4f), -80.f, Duration);
	if (Aura)
	{
		Aura->Paint(Element);
		Aura->Look->SetScalarParameterValue(TEXT("Dome"), 1.f);
		// The dome stays where it was raised.
		Aura->Followed = nullptr;
	}
	return Aura;
}

AAshenAura* AAshenAura::Heal(AActor* Around, bool bOverTime, float Duration)
{
	const FVector Scale = bOverTime ? FVector(1.15f, 1.15f, 1.7f) : FVector(1.3f, 1.3f, 2.1f);
	// The column stands on the floor, a capsule's half height below the hero.
	AAshenAura* Aura = Make(Around, TEXT("Cylinder"), TEXT("M_AshenHeal"), Scale, Scale.Z * 50.f - 92.f, Duration);
	if (Aura)
	{
		Aura->bBurst = !bOverTime;
		Aura->Look->SetScalarParameterValue(TEXT("Mode"), bOverTime ? 1.f : 0.f);
		Aura->Look->SetVectorParameterValue(TEXT("ColorA"), Raw(0x6fe08a));
		Aura->Look->SetVectorParameterValue(TEXT("ColorB"), Raw(0x8dffa8));
	}
	return Aura;
}

void AAshenAura::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Struck = FMath::Max(0.f, Struck - DeltaSeconds * 3.f);
	if (const AActor* Around = Followed.Get())
	{
		SetActorLocation(Around->GetActorLocation() + FVector(0.f, 0.f, Raise));
	}
	const bool bOver = bStopped || Age >= Lasts;
	if (bBurst)
	{
		// Quick to appear, slow to fade, and widening as it goes.
		const float Progress = FMath::Clamp(Age / Lasts, 0.f, 1.f);
		Shown = FMath::Min(1.f, Progress * 6.f) * FMath::Square(1.f - Progress);
		const float Wide = 1.f + 0.4f * Progress;
		SetActorScale3D(Size * FVector(Wide, Wide, 1.f + 0.15f * Progress));
		Look->SetScalarParameterValue(TEXT("Progress"), Progress);
		Shown = FMath::Min(Shown * 1.4f, 1.f);
	}
	else if (!bOver)
	{
		Shown = FMath::Min(1.f, Shown + DeltaSeconds * 4.f);
		const float Breathe = 1.f + 0.02f * FMath::Sin(Age * 3.8f) + 0.06f * Struck;
		SetActorScale3D(Size * Breathe);
	}
	else
	{
		Pop = FMath::Min(1.f, Pop + DeltaSeconds * 3.2f);
		SetActorScale3D(Size * (1.f + 0.35f * Pop));
	}
	Look->SetScalarParameterValue(TEXT("Fade"), Shown * (1.f - Pop));
	Look->SetScalarParameterValue(TEXT("Hit"), Struck);
	if (bOver && (bBurst || Pop >= 1.f))
	{
		Destroy();
	}
}
