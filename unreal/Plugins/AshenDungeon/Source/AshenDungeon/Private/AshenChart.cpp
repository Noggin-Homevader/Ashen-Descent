#include "AshenChart.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Actor.h"
#include "TextureResource.h"

void FAshenChart::Lay(int32 InWide, int32 InHigh, double InCell, const FVector2D& InCorner, const FLinearColor& Earth, const FLinearColor& Pool)
{
	Wide = InWide;
	High = InHigh;
	Cell = InCell;
	Ground = Earth;
	Deep = Pool;
	Cells.Init(ECell::Solid, Wide * High);
	Lift.Init(0.f, Wide * High);
	Seen.Init(false, Wide * High);
	Bounds = FBox2D(InCorner, InCorner + FVector2D(High, Wide) * Cell);
	Paint.Init(FColor(0, 0, 0, 0), Wide * High * Dots * Dots);
	UTexture2D* Made = UTexture2D::CreateTransient(Wide * Dots, High * Dots, PF_B8G8R8A8);
	Made->SRGB = true;
	Made->Filter = TF_Bilinear;
	Made->AddressX = Made->AddressY = TA_Clamp;
	Made->NeverStream = true;
	if (void* To = Made->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE))
	{
		FMemory::Memzero(To, Paint.Num() * sizeof(FColor));
	}
	Made->GetPlatformData()->Mips[0].BulkData.Unlock();
	Made->UpdateResource();
	Picture.Reset(Made);
}

void FAshenChart::Reveal(int32 Index)
{
	if (Seen.IsValidIndex(Index) && !Seen[Index])
	{
		Seen[Index] = true;
		Fresh.Add(Index);
		if (Cells[Index] != ECell::Solid)
		{
			Known += Bounds.Min + FVector2D(Index / Wide + 0.5, Index % Wide + 0.5) * Cell;
		}
	}
}

FColor FAshenChart::Dot(double Column, double Row) const
{
	// Every dot takes a soft share of the nine cells about it: corners come out round, and edges smooth.
	const int32 C = FMath::FloorToInt(Column), R = FMath::FloorToInt(Row);
	double Across[3], Along[3];
	auto Share = [](double At, double (&Out)[3])
	{
		const double T = At - FMath::FloorToDouble(At);
		Out[0] = 0.5 * (1.0 - T) * (1.0 - T);
		Out[2] = 0.5 * T * T;
		Out[1] = 1.0 - Out[0] - Out[2];
	};
	Share(Column, Across);
	Share(Row, Along);
	double Open = 0.0, Pit = 0.0, Lit = 0.0, Rise = 0.0, Pillar = 0.0;
	for (int32 Y = 0; Y < 3; ++Y)
	{
		for (int32 X = 0; X < 3; ++X)
		{
			const int32 CX = C + X - 1, CY = R + Y - 1;
			if (CX < 0 || CY < 0 || CX >= Wide || CY >= High)
			{
				continue;
			}
			const int32 Index = CY * Wide + CX;
			const double Part = Across[X] * Along[Y];
			Lit += Seen[Index] ? Part : 0.0;
			if (Cells[Index] != ECell::Solid)
			{
				Open += Part;
				Rise += Part * Lift[Index];
				Pit += Cells[Index] == ECell::Pit ? Part : 0.0;
			}
			if (Cells[Index] == ECell::Pillar)
			{
				Pillar = FMath::Max(Pillar, 1.0 - FMath::SmoothStep(0.30, 0.42, FMath::Sqrt(FMath::Square(Column - CX - 0.5) + FMath::Square(Row - CY - 0.5))));
			}
		}
	}
	const double Fog = FMath::SmoothStep(0.15, 0.75, Lit);
	const double Within = FMath::SmoothStep(0.44, 0.54, Open), Rim = FMath::SmoothStep(0.24, 0.36, Open) * (1.0 - Within);
	if (Fog <= 0.0 || (Within <= 0.0 && Rim <= 0.0))
	{
		return FColor(0, 0, 0, 0);
	}
	// What lies high is paler than what lies low.
	const float Span = FMath::Max(Top - Low, 1.f), Height = Open > 0.0 ? FMath::Clamp((float(Rise / Open) - Low) / Span, 0.f, 1.f) : 0.f;
	FLinearColor Shade = Ground * (Top - Low > 10.f ? 0.62f + 0.75f * Height : 0.85f);
	const int32 Here = C >= 0 && R >= 0 && C < Wide && R < High ? R * Wide + C : INDEX_NONE;
	if (Here != INDEX_NONE && Cells[Here] == ECell::Step)
	{
		// Treads, across the way it climbs.
		const float Before = Lift.IsValidIndex(Here - Wide) ? Lift[Here - Wide] : 0.f, After = Lift.IsValidIndex(Here + Wide) ? Lift[Here + Wide] : 0.f;
		const bool bAhead = FMath::Abs(After - Before) > 1.f && R > 0 && Cells[Here - Wide] != ECell::Solid;
		Shade = FMath::Lerp(Shade, FLinearColor(0.72f, 0.6f, 0.36f), FMath::Frac((bAhead ? Row : Column) * 4.0) < 0.5 ? 0.75f : 0.15f);
	}
	// Lines of equal height, where the land climbs far.
	if (Span > 260.f)
	{
		const float Lines = Height * Span / 120.f, Off = FMath::Abs(FMath::Frac(Lines) - 0.5f);
		Shade = Shade * (Off > 0.44f ? 0.72f : 1.f);
	}
	const double Wet = FMath::SmoothStep(0.36, 0.52, Pit);
	Shade = FMath::Lerp(Shade, Deep, float(Wet));
	Shade = FMath::Lerp(Shade, Deep * 2.2f, float(FMath::SmoothStep(0.24, 0.36, Pit) * (1.0 - Wet)) * 0.6f);
	Shade = FMath::Lerp(Shade, FLinearColor(0.035f, 0.03f, 0.024f), float(Pillar) * 0.9f);
	// The wall is one pale line, darker just inside it.
	Shade = Shade * float(0.62 + 0.38 * FMath::SmoothStep(0.54, 0.86, Open));
	Shade = FMath::Lerp(FLinearColor(0.78f, 0.66f, 0.42f), Shade, float(Within));
	Shade.A = float(Fog * FMath::Max(Within * 0.96, Rim));
	return Shade.ToFColor(true);
}

void FAshenChart::Refresh()
{
	UTexture2D* Made = Cast<UTexture2D>(Picture.Get());
	if (Fresh.IsEmpty() || !Made)
	{
		return;
	}
	float NowTop = -MAX_flt, NowLow = MAX_flt;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		if (Cells[Index] != ECell::Solid)
		{
			NowTop = FMath::Max(NowTop, Lift[Index]);
			NowLow = FMath::Min(NowLow, Lift[Index]);
		}
	}
	Top = NowTop;
	Low = NowLow;
	TSet<int32> Stale;
	for (const int32 Index : Fresh)
	{
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 DX = -1; DX <= 1; ++DX)
			{
				const int32 X = Index % Wide + DX, Y = Index / Wide + DY;
				if (X >= 0 && Y >= 0 && X < Wide && Y < High)
				{
					Stale.Add(Y * Wide + X);
				}
			}
		}
	}
	Fresh.Reset();
	const int32 Across = Wide * Dots, Down = High * Dots;
	for (const int32 Index : Stale)
	{
		const int32 CX = Index % Wide, CY = Index / Wide;
		for (int32 Y = 0; Y < Dots; ++Y)
		{
			for (int32 X = 0; X < Dots; ++X)
			{
				Paint[(Down - 1 - (CY * Dots + Y)) * Across + CX * Dots + X] = Dot(CX + (X + 0.5) / Dots, CY + (Y + 0.5) / Dots);
			}
		}
	}
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Across, Down);
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Paint.Num() * sizeof(FColor)));
	FMemory::Memcpy(Copy, Paint.GetData(), Paint.Num() * sizeof(FColor));
	Made->UpdateTextureRegions(0, 1, Region, Across * sizeof(FColor), sizeof(FColor), Copy, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		FMemory::Free(Data);
		delete Regions;
	});
}

void FAshenChart::Photograph(AActor* Owner, const FVector& Middle, float Reach)
{
	UTextureRenderTarget2D* Made = NewObject<UTextureRenderTarget2D>(Owner);
	Made->RenderTargetFormat = RTF_RGBA8_SRGB;
	Made->ClearColor = FLinearColor::Black;
	Made->InitAutoFormat(1536, 1536);
	Made->UpdateResourceImmediate(true);
	USceneCaptureComponent2D* Eye = NewObject<USceneCaptureComponent2D>(Owner);
	Eye->bCaptureEveryFrame = Eye->bCaptureOnMovement = false;
	Eye->SetupAttachment(Owner->GetRootComponent());
	Eye->RegisterComponent();
	Eye->SetWorldLocationAndRotation(Middle + FVector(0.0, 0.0, 9000.0), FRotator(-90.f, 0.f, 0.f));
	Eye->ProjectionType = ECameraProjectionMode::Orthographic;
	Eye->OrthoWidth = Reach * 2.f;
	// The things themselves, without the hour of the day.
	Eye->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
	Eye->TextureTarget = Made;
	Eye->ShowFlags.SetSkeletalMeshes(false);
	Eye->ShowFlags.SetFog(false);
	Eye->ShowFlags.SetParticles(false);
	Eye->CaptureScene();
	Eye->DestroyComponent();
	TArray<FColor> Seen_;
	if (FTextureRenderTargetResource* From = Made->GameThread_GetRenderTargetResource(); From && From->ReadPixels(Seen_) && Seen_.Num() == 1536 * 1536)
	{
		// Lifted, and warmed as a drawn map is.
		for (FColor& Dot_ : Seen_)
		{
			const FLinearColor Is(Dot_);
			const float Light = Is.GetLuminance(), Up = FMath::Pow(FMath::Max(Light, 0.0005f), 0.62f) * 1.15f / FMath::Max(Light, 0.0005f);
			FLinearColor Now(Is.R * Up, Is.G * Up, Is.B * Up, 1.f);
			Now = FMath::Lerp(Now, FLinearColor(0.62f, 0.5f, 0.33f) * FMath::Pow(FMath::Max(Light, 0.0005f), 0.45f) * 1.5f, 0.3f);
			Dot_ = Now.GetClamped().ToFColor(true);
			Dot_.A = 255;
		}
		UTexture2D* Kept = UTexture2D::CreateTransient(1536, 1536, PF_B8G8R8A8);
		Kept->SRGB = true;
		Kept->AddressX = Kept->AddressY = TA_Clamp;
		Kept->NeverStream = true;
		if (void* To = Kept->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE))
		{
			FMemory::Memcpy(To, Seen_.GetData(), Seen_.Num() * sizeof(FColor));
		}
		Kept->GetPlatformData()->Mips[0].BulkData.Unlock();
		Kept->UpdateResource();
		bPhoto = true;
		Bounds = Known = FBox2D(FVector2D(Middle) - FVector2D(Reach), FVector2D(Middle) + FVector2D(Reach));
		Picture.Reset(Kept);
		return;
	}
	bPhoto = true;
	Bounds = Known = FBox2D(FVector2D(Middle) - FVector2D(Reach), FVector2D(Middle) + FVector2D(Reach));
	Picture.Reset(Made);
}
