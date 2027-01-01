#include "AshenMirror.h"

#include "AshenHeroBody.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Character.h"

AAshenMirror::AAshenMirror()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Eye = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Eye"));
	Eye->SetupAttachment(RootComponent);
	Eye->bCaptureEveryFrame = false;
	Eye->bCaptureOnMovement = false;
	Eye->bAlwaysPersistRenderingState = true;
	Eye->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Eye->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Eye->FOVAngle = 26.f;
	Eye->ShowFlags.SetFog(false);
	Eye->ShowFlags.SetAtmosphere(false);
	Eye->ShowFlags.SetMotionBlur(false);
	Eye->ShowFlags.SetBloom(false);
	Eye->ShowFlags.SetEyeAdaptation(false);
	// Seen by its own exposure, not the dungeon's.
	Eye->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Eye->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Eye->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Eye->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Eye->PostProcessSettings.bOverride_AutoExposureBias = true;
	Eye->PostProcessSettings.AutoExposureBias = 0.4f;
	Eye->PostProcessBlendWeight = 1.f;
}

void AAshenMirror::Watch(ACharacter* InHero)
{
	Hero = InHero;
	if (!InHero)
	{
		return;
	}
	Picture = NewObject<UTextureRenderTarget2D>(this);
	Picture->ClearColor = FLinearColor(0.012f, 0.008f, 0.006f);
	Picture->InitCustomFormat(720, 1200, PF_B8G8R8A8, false);
	Eye->TextureTarget = Picture;
	Eye->ShowOnlyActors.Add(InHero);
	Yaw = InHero->GetActorRotation().Yaw;
	// Lit from in front, from the side and from behind, about the hero wherever they stand.
	auto Lamp = [this](const FVector& At, const FColor& Colour, float Strength)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = 700.f;
		Light->LightColor = Colour;
		Light->SourceRadius = 20.f;
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetRelativeLocation(At);
	};
	Lamp(FVector(210.f, 130.f, 120.f), FColor(255, 232, 205), 7.f);
	Lamp(FVector(190.f, -170.f, 20.f), FColor(255, 205, 160), 3.f);
	Lamp(FVector(-170.f, -90.f, 150.f), FColor(150, 170, 255), 8.f);
	// The hero goes on breathing while the world waits.
	InHero->GetMesh()->SetTickableWhenPaused(true);
	if (UAshenHeroBody* Body = InHero->FindComponentByClass<UAshenHeroBody>())
	{
		Body->SetTickableWhenPaused(true);
	}
	bMeshTicked = true;
	Place();
}

void AAshenMirror::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bMeshTicked && Hero.IsValid())
	{
		Hero->GetMesh()->SetTickableWhenPaused(false);
		if (UAshenHeroBody* Body = Hero->FindComponentByClass<UAshenHeroBody>())
		{
			Body->SetTickableWhenPaused(false);
		}
	}
	Super::EndPlay(Reason);
}

void AAshenMirror::Turn(float Degrees)
{
	Yaw += Degrees;
}

void AAshenMirror::Near(float By)
{
	Wanted = FMath::Clamp(Wanted + By, 0.f, 1.f);
}

void AAshenMirror::Place()
{
	if (!Hero.IsValid())
	{
		return;
	}
	const FVector Feet = Hero->GetActorLocation() - FVector(0.0, 0.0, Hero->GetSimpleCollisionHalfHeight());
	// The lamps turn with the eye, so every side of the hero is lit alike.
	SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, 95.0), FRotator(0.f, Yaw, 0.f));
	const double Away = FMath::Lerp(415.0, 135.0, Closeness), High = FMath::Lerp(-4.0, 70.0, Closeness);
	const FVector From(Away, 0.0, High + FMath::Lerp(18.0, 3.0, Closeness));
	Eye->SetRelativeLocationAndRotation(From, (FVector(0.0, 0.0, High) - From).Rotation());
}

void AAshenMirror::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Closeness = FMath::FInterpTo(Closeness, Wanted, DeltaSeconds, 7.f);
	Place();
	if (Picture)
	{
		Eye->CaptureScene();
	}
}
