#include "AshenShards.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

int32 AAshenShards::Standing = 0;

AAshenShards::AAshenShards()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AAshenShards::Play(UWorld* World, const FVector& At, FName Element, FName Skill, const FLinearColor& Light, float Reach, bool bRing, float Wait)
{
	static const TMap<FName, const TCHAR*> Models = { { TEXT("Ice"), TEXT("fx_ice") }, { TEXT("Earth"), TEXT("fx_rock") }, { TEXT("Primal"), TEXT("fx_rock") }, { TEXT("Fire"), TEXT("fx_lava") }, { TEXT("Nature"), TEXT("fx_thorn") },
		{ TEXT("Shadow"), TEXT("fx_glass") }, { TEXT("Death"), TEXT("fx_hand") }, { TEXT("Arcane"), TEXT("fx_ice") }, { TEXT("Holy"), TEXT("fx_ice") } };
	const TCHAR* const* Model = Models.Find(Element);
	// Only so much stands at once, however fast the spells come.
	if (!World || !Model || Standing > 34)
	{
		return;
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), *Model, *Model, *Model), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return;
	}
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAshenShards* Made = World->SpawnActor<AAshenShards>(At, FRotator::ZeroRotator, How);
	if (!Made)
	{
		return;
	}
	const FRandomStream Own(GetTypeHash(Skill.ToString()));
	const int32 Count = bRing ? 6 + Own.RandHelper(5) : 1;
	const float Far = Own.FRandRange(0.48f, 0.8f), Turn = FMath::FRand() * 360.f, Tall = Own.FRandRange(0.8f, 1.25f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Angle = Turn + 360.f * Index / Count;
		const FVector Out = bRing ? FRotator(0.f, Angle, 0.f).Vector() : FVector::ZeroVector;
		FVector Place = At + Out * Reach * Far;
		FHitResult Floor;
		FCollisionObjectQueryParams Ground(ECC_WorldStatic);
		if (!World->LineTraceSingleByObjectType(Floor, Place + FVector(0.f, 0.f, 60.f), Place - FVector(0.f, 0.f, 420.f), Ground) || Floor.ImpactNormal.Z < 0.6f)
		{
			continue;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Made);
		Piece->SetStaticMesh(Mesh);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetupAttachment(Made->RootComponent);
		Piece->RegisterComponent();
		Piece->SetVisibility(false);
		if (UMaterialInstanceDynamic* Paint = Piece->CreateDynamicMaterialInstance(0))
		{
			const FLinearColor Lit = Light / FMath::Max(Light.GetMax(), 0.05f);
			Paint->SetVectorParameterValue(TEXT("Rune"), Lit);
			Paint->SetVectorParameterValue(TEXT("Gem"), Lit);
			Paint->SetScalarParameterValue(TEXT("Loose"), 1.f);
			Paint->SetScalarParameterValue(TEXT("Live"), 2.f);
			Paint->SetScalarParameterValue(TEXT("GemPower"), Element == TEXT("Ice") ? 1.1f : 2.f);
		}
		const float Scale = (bRing ? FMath::Clamp(Reach / 460.f, 0.32f, 0.85f) : FMath::Clamp(Reach / 210.f, 0.45f, 1.15f)) * Tall * FMath::FRandRange(0.85f, 1.15f);
		Made->Pieces.Add({ Piece, Floor.ImpactPoint, -Wait - (bRing ? 0.05f + 0.02f * (Index % 3) : 0.f), bRing ? 0.55f : 0.8f, Scale, FMath::FRandRange(0.f, 360.f), bRing ? 16.f : 0.f });
		++Standing;
	}
	if (Made->Pieces.IsEmpty())
	{
		Made->Destroy();
	}
}

void AAshenShards::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FVector Middle = GetActorLocation();
	for (int32 Index = Pieces.Num() - 1; Index >= 0; --Index)
	{
		FPiece& Each = Pieces[Index];
		UStaticMeshComponent* Mesh = Each.Mesh.Get();
		const float Was = Each.Age;
		Each.Age += DeltaSeconds;
		const float Gone = FMath::Clamp((Each.Age - 0.13f - Each.Holds) / 0.4f, 0.f, 1.f);
		if (!Mesh || Gone >= 1.f)
		{
			if (Mesh)
			{
				Mesh->DestroyComponent();
			}
			Pieces.RemoveAtSwap(Index);
			--Standing;
			continue;
		}
		if (Each.Age < 0.f)
		{
			continue;
		}
		if (Was < 0.f || !Mesh->IsVisible())
		{
			Mesh->SetVisibility(true);
		}
		const float U = FMath::Clamp(Each.Age / 0.13f, 0.f, 1.f);
		const float Up = (1.f - FMath::Pow(1.f - U, 3.f) * (1.f - 1.8f * U)) * (1.f - Gone * Gone);
		// Those of a ring lean away from whoever called them.
		const FVector Out = (Each.At - Middle).GetSafeNormal2D();
		const FQuat Lean = Out.IsNearlyZero() ? FQuat::Identity : FQuat(FVector::CrossProduct(FVector::UpVector, Out), FMath::DegreesToRadians(Each.Lean));
		Mesh->SetWorldLocationAndRotation(Each.At + FVector(0.f, 0.f, (Up - 1.f) * 280.f * Each.Scale - 3.f), Lean * FRotator(0.f, Each.Yaw, 0.f).Quaternion());
		Mesh->SetWorldScale3D(FVector(Each.Scale * (0.7f + 0.3f * Up), Each.Scale * (0.7f + 0.3f * Up), Each.Scale * (0.5f + 0.5f * Up)));
	}
	if (Pieces.IsEmpty())
	{
		Destroy();
	}
}

void AAshenShards::EndPlay(const EEndPlayReason::Type Reason)
{
	Standing = FMath::Max(0, Standing - Pieces.Num());
	Pieces.Reset();
	Super::EndPlay(Reason);
}
