#include "AshenStage.h"

#include "AshenCombat.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AAshenStage::AAshenStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Eye = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
	Eye->SetupAttachment(RootComponent);
	Eye->FieldOfView = 38.f;
	Eye->bUsePawnControlRotation = false;
}

void AAshenStage::Piece(const TCHAR* Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, bool bSolid, bool bGlows)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Mesh->SetCastShadow(!bGlows);
	Mesh->RegisterComponent();
	Mesh->SetRelativeLocation(At);
	Mesh->SetRelativeScale3D(Size / 100.0);
	AshenCombat::Tint(Mesh, Colour);
}

void AAshenStage::BeginPlay()
{
	Super::BeginPlay();
	const FLinearColor Violet(0.035f, 0.018f, 0.075f), Brass(0.42f, 0.24f, 0.05f), Dark(0.012f, 0.008f, 0.007f), Wax(0.62f, 0.52f, 0.36f), Flame(6.f, 2.6f, 0.6f);
	// Three steps of violet stone, each edged in brass.
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, 0.f), FVector(330.f, 330.f, 16.f), Violet, true);
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, 7.f), FVector(318.f, 318.f, 3.f), Brass);
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, 13.f), FVector(230.f, 230.f, 18.f), Violet * 1.3f, true);
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, 22.f), FVector(216.f, 216.f, 2.f), Brass);
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, 22.6f), FVector(196.f, 196.f, 2.f), Violet * 1.6f, true);
	Piece(TEXT("Cylinder"), FVector(0.f, 0.f, -12.f), FVector(3000.f, 3000.f, 8.f), Dark, true);
	// Dark hangings all round, so nothing of the world shows.
	for (int32 Side = 0; Side < 12; ++Side)
	{
		const float Angle = UE_TWO_PI * Side / 12.f;
		UStaticMeshComponent* Cloth = NewObject<UStaticMeshComponent>(this);
		Cloth->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Cloth->SetupAttachment(RootComponent);
		Cloth->SetCollisionProfileName(TEXT("NoCollision"));
		Cloth->RegisterComponent();
		Cloth->SetRelativeLocationAndRotation(FVector(FMath::Cos(Angle) * 1100.f, FMath::Sin(Angle) * 1100.f, 500.f), FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f));
		Cloth->SetRelativeScale3D(FVector(0.2f, 6.2f, 12.f));
		AshenCombat::Tint(Cloth, Dark * 1.4f);
	}
	Piece(TEXT("Cube"), FVector(0.f, 0.f, 1080.f), FVector(2600.f, 2600.f, 20.f), Dark);
	// Candles about the dais.
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float Angle = UE_TWO_PI * (Index + 0.5f) / 6.f;
		const FVector At(FMath::Cos(Angle) * 138.f, FMath::Sin(Angle) * 138.f, 0.f);
		const float High = 34.f + 16.f * (Index % 3);
		Piece(TEXT("Cylinder"), At + FVector(0.f, 0.f, 8.f + High / 2.f), FVector(13.f, 13.f, High), Violet * 0.7f);
		Piece(TEXT("Cylinder"), At + FVector(0.f, 0.f, 8.f + High + 7.f), FVector(6.f, 6.f, 14.f), Wax);
		Piece(TEXT("Sphere"), At + FVector(0.f, 0.f, 8.f + High + 19.f), FVector(4.f, 4.f, 10.f), Flame, false, true);
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = 3.f;
		Light->AttenuationRadius = 420.f;
		Light->LightColor = FColor(255, 170, 92);
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetRelativeLocation(At + FVector(0.f, 0.f, High + 34.f));
		Candles.Add(Light);
	}
	// A warm light from the front, a cool one behind to draw the figure off the dark.
	auto Spot = [this](const FVector& At, const FColor& Colour, float Strength, bool bShadow)
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = 1100.f;
		Light->LightColor = Colour;
		Light->OuterConeAngle = 40.f;
		Light->InnerConeAngle = 18.f;
		Light->SourceRadius = 24.f;
		Light->CastShadows = bShadow;
		Light->RegisterComponent();
		Light->SetRelativeLocationAndRotation(At, (FVector(0.f, 0.f, 115.f) - At).Rotation());
	};
	Spot(FVector(360.f, 250.f, 330.f), FColor(255, 226, 190), 42.f, true);
	Spot(FVector(330.f, -330.f, 180.f), FColor(255, 196, 140), 13.f, false);
	Spot(FVector(-330.f, -170.f, 330.f), FColor(130, 150, 255), 48.f, false);
	Look(false, 0.f);
}

void AAshenStage::Look(bool bNear, float Aside)
{
	const float Away = bNear ? 205.f : 620.f, High = bNear ? 189.f : 138.f;
	// Aside is a share of the view the figure should stand left of its middle.
	const float Half = FMath::Tan(FMath::DegreesToRadians(Eye->FieldOfView / 2.f)) * Away;
	Wanted = FVector(Away, -Half * Aside, High);
	Facing = FRotator(bNear ? -1.f : -2.f, 180.f, 0.f);
}

void AAshenStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Eye->SetRelativeLocation(bSettled ? FMath::VInterpTo(Eye->GetRelativeLocation(), Wanted, DeltaSeconds, 5.f) : Wanted);
	Eye->SetRelativeRotation(Facing);
	bSettled = true;
	for (int32 Index = 0; Index < Candles.Num(); ++Index)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		Candles[Index]->SetIntensity(3.f + 0.7f * FMath::Sin(Now * 11.f + Index * 2.f) * FMath::Sin(Now * 5.3f + Index));
	}
}
