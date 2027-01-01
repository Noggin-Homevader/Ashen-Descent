#include "AshenField.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

UAshenField::UAshenField()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
}

void UAshenField::Begin(const FVector& InMiddle, float InSpan, int32 InDots, const FLinearColor& Colour, float Rim)
{
	Middle = InMiddle;
	Span = InSpan;
	Dots = InDots;
	// The reach either side of an edge that is remembered: enough for the rim and for smooth curves between dots.
	Reach = FMath::Max(Rim * 3.f, Span / Dots * 4.f);
	SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	SetWorldLocationAndRotation(Middle, FRotator::ZeroRotator);
	SetWorldScale3D(FVector(Span / 100.f, Span / 100.f, 1.f));
	Kept = UTexture2D::CreateTransient(Dots, Dots, PF_B8G8R8A8);
	if (Kept)
	{
		Kept->SRGB = false;
		Kept->Filter = TF_Bilinear;
		Kept->AddressX = Kept->AddressY = TA_Clamp;
		Kept->NeverStream = true;
		Kept->UpdateResource();
	}
	if (UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_DangerField.M_DangerField")))
	{
		Paint = UMaterialInstanceDynamic::Create(Look, this);
		Paint->SetVectorParameterValue(TEXT("Colour"), Colour);
		Paint->SetTextureParameterValue(TEXT("Field"), Kept);
		Paint->SetScalarParameterValue(TEXT("Rim"), Rim);
		Paint->SetScalarParameterValue(TEXT("Reach"), Reach);
		SetMaterial(0, Paint);
	}
	Wipe();
	SetVisibility(false);
}

void UAshenField::Wipe()
{
	Far.Init(Reach, Dots * Dots);
	Near.Init(0.f, Dots * Dots);
	bBlank = true;
}

void UAshenField::Lay(const FVector& At, float Radius, float Done)
{
	const float Cell = Span / Dots;
	const float X = (At.X - Middle.X + Span * 0.5f) / Cell - 0.5f, Y = (At.Y - Middle.Y + Span * 0.5f) / Cell - 0.5f, Wide = (Radius + Reach) / Cell;
	const int32 X0 = FMath::Max(0, FMath::FloorToInt(X - Wide)), X1 = FMath::Min(Dots - 1, FMath::CeilToInt(X + Wide)), Y0 = FMath::Max(0, FMath::FloorToInt(Y - Wide)), Y1 = FMath::Min(Dots - 1, FMath::CeilToInt(Y + Wide));
	for (int32 J = Y0; J <= Y1; ++J)
	{
		for (int32 I = X0; I <= X1; ++I)
		{
			const float Here = FMath::Sqrt(FMath::Square(I - X) + FMath::Square(J - Y)) * Cell - Radius;
			const int32 Dot = J * Dots + I;
			if (Here < Far[Dot])
			{
				Far[Dot] = Here;
			}
			if (Here < Cell)
			{
				Near[Dot] = FMath::Max(Near[Dot], Done);
			}
		}
	}
	bBlank = false;
}

void UAshenField::Spare(const UAshenField& Other)
{
	if (Other.Dots != Dots || Other.bBlank)
	{
		return;
	}
	for (int32 Dot = 0; Dot < Far.Num(); ++Dot)
	{
		Far[Dot] = FMath::Max(Far[Dot], -Other.Far[Dot]);
	}
}

void UAshenField::Show()
{
	if (bShown == bBlank)
	{
		bShown = !bBlank;
		SetVisibility(bShown);
	}
	if (bBlank || !Kept)
	{
		return;
	}
	FColor* Colours = new FColor[Dots * Dots];
	for (int32 Dot = 0; Dot < Dots * Dots; ++Dot)
	{
		Colours[Dot] = FColor(FMath::RoundToInt((FMath::Clamp(Far[Dot] / Reach, -1.f, 1.f) * 0.5f + 0.5f) * 255.f), FMath::RoundToInt(FMath::Clamp(Near[Dot], 0.f, 1.f) * 255.f), 0, 255);
	}
	FUpdateTextureRegion2D* Whole = new FUpdateTextureRegion2D(0, 0, 0, 0, Dots, Dots);
	Kept->UpdateTextureRegions(0, 1, Whole, Dots * sizeof(FColor), sizeof(FColor), reinterpret_cast<uint8*>(Colours), [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] reinterpret_cast<FColor*>(Data);
		delete Regions;
	});
}

void UAshenField::SetDone(float Done)
{
	if (Paint)
	{
		Paint->SetScalarParameterValue(TEXT("Done"), Done);
	}
}
