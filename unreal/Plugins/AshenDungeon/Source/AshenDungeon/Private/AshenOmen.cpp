#include "AshenOmen.h"

#include "AshenField.h"
#include "Engine/World.h"

AAshenOmen::AAshenOmen()
{
	PrimaryActorTick.bCanEverTick = true;
	Field = CreateDefaultSubobject<UAshenField>(TEXT("Field"));
	RootComponent = Field;
}

AAshenOmen* AAshenOmen::Raise(UWorld* World, const TArray<FSpot>& Spots, float Seconds, const FLinearColor& Colour)
{
	AAshenOmen* Made = World && Spots.Num() ? World->SpawnActor<AAshenOmen>(Spots[0].At, FRotator::ZeroRotator) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	Made->Lasts = FMath::Max(Seconds, 0.05f);
	// One sheet over all of it, on the highest floor that any of it lies on.
	FBox Round(ForceInit);
	double High = -UE_BIG_NUMBER;
	for (const FSpot& Each : Spots)
	{
		FHitResult Ground;
		const bool bFound = World->LineTraceSingleByObjectType(Ground, Each.At + FVector(0.0, 0.0, 90.0), Each.At - FVector(0.0, 0.0, 320.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		const FVector Lies = bFound ? FVector(Ground.ImpactPoint) : Each.At;
		// A wall or a kerb beside the way is not the floor.
		if (bFound && Lies.Z < Spots[0].At.Z + 45.0)
		{
			High = FMath::Max(High, Lies.Z);
		}
		Made->Marked.Add({ Lies, Each.Radius });
		Round += FBox(Each.At - FVector(Each.Radius), Each.At + FVector(Each.Radius));
	}
	const FVector Centre(Round.GetCenter().X, Round.GetCenter().Y, (High > -1.e9 ? High : Spots[0].At.Z) + 4.0);
	Made->Field->Begin(Centre, FMath::Max(Round.GetSize().X, Round.GetSize().Y) + 60.0, 128, Colour, 11.f);
	for (const FSpot& Each : Made->Marked)
	{
		Made->Field->Lay(Each.At, Each.Radius, 0.f);
	}
	Made->Field->Show();
	return Made;
}

TArray<AAshenOmen::FSpot> AAshenOmen::Lane(const FVector& From, const FVector& Way, float Long, float Half)
{
	TArray<FSpot> Out;
	const int32 Count = FMath::Max(2, FMath::CeilToInt(Long / (Half * 0.35f)));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Out.Add({ From + Way * (Half * 0.6f + (Long - Half) * Index / (Count - 1)), Half });
	}
	return Out;
}

TArray<AAshenOmen::FSpot> AAshenOmen::Cone(const FVector& From, const FVector& Way, float Long, float HalfAngle)
{
	TArray<FSpot> Out;
	for (float Far = 70.f; Far < Long; Far += 34.f)
	{
		const float Wide = Far * FMath::Tan(FMath::DegreesToRadians(HalfAngle)), Radius = FMath::Clamp(Wide * 0.5f, 26.f, 70.f);
		const int32 Across = FMath::Max(1, FMath::CeilToInt((Wide - Radius) * 2.f / (Radius * 0.8f)) + 1);
		for (int32 Index = 0; Index < Across; ++Index)
		{
			const float Off = Across > 1 ? FMath::Lerp(-1.f, 1.f, float(Index) / (Across - 1)) * FMath::Max(0.f, FMath::DegreesToRadians(HalfAngle) - Radius / Far) : 0.f;
			Out.Add({ From + Way.RotateAngleAxis(FMath::RadiansToDegrees(Off), FVector::UpVector) * Far, Radius });
		}
	}
	return Out;
}

bool AAshenOmen::Holds(const FVector& Where) const
{
	return Marked.ContainsByPredicate([&Where](const FSpot& Each) { return FVector::Dist2D(Each.At, Where) < Each.Radius + 14.f && FMath::Abs(Where.Z - Each.At.Z) < 260.0; });
}

void AAshenOmen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Lasts + 0.05f)
	{
		Destroy();
		return;
	}
	Field->SetDone(FMath::Clamp(Age / Lasts, 0.f, 1.f));
}
