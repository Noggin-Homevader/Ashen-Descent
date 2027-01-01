#include "AshenVillager.h"

#include "AshenDyes.h"
#include "AshenModels.h"
#include "AshenMonsterBody.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AAshenVillager::AAshenVillager()
{
	PrimaryActorTick.bCanEverTick = true;
	UCapsuleComponent* Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(30.f, 90.f);
	Capsule->SetCollisionProfileName(TEXT("NoCollision"));
	RootComponent = Capsule;
}

void AAshenVillager::Settle(const TArray<FString>& Outfit, const FAshenPalette& Palette, float Stature, const TArray<FVector>& InRound, float InPace, bool bInTalks,
	const FString& Called, float Broad, int32 Trait)
{
	Round = InRound;
	Pace = InPace > 1.f ? FMath::Clamp(InPace * 1.25f, 88.f, 165.f) : InPace;
	bTalks = bInTalks;
	HomeYaw = GetActorRotation().Yaw;
	Body = NewObject<UAshenMonsterBody>(this);
	Body->RegisterComponent();
	Body->WearFolk(RootComponent, Outfit, Palette, Stature, Broad, Trait);
	// Far off they move a little less smoothly.
	Body->SetComponentTickInterval(0.f);
	UntilTalk = FMath::FRandRange(2.f, 8.f);
	if (!Called.IsEmpty())
	{
		Label = NewObject<UTextRenderComponent>(this);
		Label->SetupAttachment(RootComponent);
		Label->SetUsingAbsoluteRotation(true);
		Label->RegisterComponent();
		Label->SetRelativeLocation(FVector(0.f, 0.f, 205.f * Stature));
		Label->SetText(FText::FromString(Called));
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetWorldSize(15.f);
		Label->SetTextRenderColor(FColor(255, 222, 160));
	}
}

void AAshenVillager::SettleBeast(const TCHAR* Kind, float Stature)
{
	bBeast = true;
	HomeYaw = GetActorRotation().Yaw;
	Body = NewObject<UAshenMonsterBody>(this);
	Body->RegisterComponent();
	if (!Body->Wear(RootComponent, Kind, 0.f, Stature))
	{
		Body->DestroyComponent();
		Body = nullptr;
		AshenModels::Wear(RootComponent, Kind, 0.f, Stature);
	}
}

void AAshenVillager::HoldStill()
{
	bStill = true;
	if (Body)
	{
		// One pose, then nothing more.
		Body->SetComponentTickInterval(100000.f);
	}
}

void AAshenVillager::Greet()
{
	if (Body && !bStill && !bBeast)
	{
		Body->Strike();
		UntilTalk = FMath::FRandRange(5.f, 9.f);
	}
}

void AAshenVillager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bStill || bBeast || IsHidden())
	{
		return;
	}
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Apart = Player ? FVector::Dist(Player->GetActorLocation(), GetActorLocation()) : 1.e6f;
	if (Body)
	{
		Body->SetComponentTickInterval(Apart > 6000.f ? 0.12f : Apart > 3000.f ? 0.05f : 0.f);
	}
	if (Label)
	{
		// Names are read close to, not across the square.
		Label->SetVisibility(Apart < 900.f);
		if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Label->SetWorldRotation(FRotator(0.f, (Camera->GetCameraLocation() - Label->GetComponentLocation()).Rotation().Yaw, 0.f));
		}
	}

	FVector Going = FVector::ZeroVector;
	const bool bGreets = Player && Apart < 260.f;
	Rest = FMath::Max(0.f, Rest - DeltaSeconds);
	if (Round.Num() > 1 && Rest <= 0.f && !(Player && Apart < 130.f))
	{
		const FVector Toward = Round[Next] - GetActorLocation();
		if (Toward.Size2D() < 38.f)
		{
			Next += Way;
			if (!Round.IsValidIndex(Next))
			{
				// To the end of the round and back again.
				Way = -Way;
				Next = FMath::Clamp(Next + 2 * Way, 0, Round.Num() - 1);
				Rest = FMath::FRandRange(3.f, 8.f);
			}
			else if (FMath::FRand() < 0.12f)
			{
				Rest = FMath::FRandRange(1.5f, 5.f);
			}
		}
		else
		{
			// They turn as they walk, and set out and pull up by degrees.
			const float Yaw = GetActorRotation().Yaw, Off = FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(Toward.Rotation().Yaw));
			SetActorRotation(FRotator(0.f, Yaw + FMath::Clamp(Off, -165.f * DeltaSeconds, 165.f * DeltaSeconds), 0.f));
			const float Slow = FMath::Clamp(1.f - FMath::Abs(Off) / 70.f, 0.f, 1.f) * (Next == 0 || Next == Round.Num() - 1 ? FMath::Clamp(static_cast<float>(Toward.Size2D()) / 70.f, 0.35f, 1.f) : 1.f);
			Going_ = FMath::FInterpConstantTo(Going_, Pace * Slow, DeltaSeconds, 130.f);
			Going = GetActorForwardVector() * Going_;
			FVector Place = GetActorLocation() + Going * DeltaSeconds;
			FHitResult Ground;
			FCollisionQueryParams Query;
			Query.AddIgnoredActor(this);
			const FVector Above(Place.X, Place.Y, Place.Z + 90.f);
			if (GetWorld()->LineTraceSingleByObjectType(Ground, Above, Above - FVector(0.f, 0.f, 400.f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				Place.Z = FMath::FInterpTo(Place.Z, Ground.ImpactPoint.Z, DeltaSeconds, 14.f);
			}
			SetActorLocation(Place);
		}
	}
	if (Going.IsZero())
	{
		Going_ = 0.f;
		// The head turns first; the feet follow only when it can turn no further.
		const float Has = GetActorRotation().Yaw, Want = bGreets ? (Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw : Round.Num() > 1 ? Has : HomeYaw;
		const float Off = FMath::FindDeltaAngleDegrees(Has, Want);
		bTurning = FMath::Abs(Off) > (bTurning ? 8.f : bGreets ? 48.f : 14.f);
		if (bTurning)
		{
			SetActorRotation(FRotator(0.f, Has + FMath::Clamp(Off, -110.f * DeltaSeconds, 110.f * DeltaSeconds), 0.f));
		}
		UntilTalk -= DeltaSeconds;
		if (UntilTalk <= 0.f && (bTalks || bGreets) && Body)
		{
			UntilTalk = FMath::FRandRange(4.f, 11.f);
			Body->Strike();
		}
	}
	if (Body)
	{
		// Eyes on whoever is near; or here and there, as people look about.
		UntilLook -= DeltaSeconds;
		if (Player && Apart < 420.f)
		{
			const FVector To = GetActorTransform().InverseTransformPositionNoScale(Player->GetActorLocation() + FVector(0.0, 0.0, 60.0)) - FVector(0.0, 0.0, 150.0);
			const float Aside = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			// To the left is the other way round from the compass.
			Body->Gaze = FMath::Abs(Aside) < 100.f ? FVector2D(FMath::Clamp(-Aside, -58.f, 58.f), FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(To.Z, To.Size2D())), -18.0, 18.0)) : FVector2D::ZeroVector;
			UntilLook = 1.f;
		}
		else if (UntilLook <= 0.f)
		{
			UntilLook = FMath::FRandRange(1.8f, 5.5f);
			Body->Gaze = FMath::FRand() < 0.45f ? FVector2D::ZeroVector : FVector2D(FMath::FRandRange(-38.f, 38.f), FMath::FRandRange(-9.f, 5.f));
		}
	}
	RootComponent->ComponentVelocity = Going;
}
