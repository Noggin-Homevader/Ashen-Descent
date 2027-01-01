#include "AshenSigil.h"

#include "AshenCombat.h"
#include "AshenMonster.h"
#include "AshenSparks.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
#include "AshenRunes.inl"

	/** Which of the eight designs each kind of spell traces. */
	const TCHAR* FigureOf(const FString& Kind)
	{
		static const TMap<FString, const TCHAR*> All = { { TEXT("arc"), TEXT("strike") }, { TEXT("dash"), TEXT("strike") }, { TEXT("blast"), TEXT("strike") }, { TEXT("proj"), TEXT("bolt") }, { TEXT("chain"), TEXT("bolt") },
			{ TEXT("nova"), TEXT("burst") }, { TEXT("storm"), TEXT("burst") }, { TEXT("zone"), TEXT("burst") }, { TEXT("ward"), TEXT("ward") }, { TEXT("bar"), TEXT("ward") }, { TEXT("wall"), TEXT("ward") },
			{ TEXT("heal"), TEXT("mend") }, { TEXT("regen"), TEXT("mend") }, { TEXT("revive"), TEXT("mend") }, { TEXT("buff"), TEXT("emp") }, { TEXT("lust"), TEXT("emp") }, { TEXT("mana"), TEXT("emp") },
			{ TEXT("mark"), TEXT("curse") }, { TEXT("fear"), TEXT("curse") }, { TEXT("ensn"), TEXT("curse") }, { TEXT("summon"), TEXT("summon") } };
		const TCHAR* const* Found = All.Find(Kind);
		return Found ? *Found : TEXT("burst");
	}

	/** The rune of each thing a blessing can raise, and its colour. */
	struct FRaised { const TCHAR* Name; int32 Rune; uint32 Colour; };
	const FRaised* RaisedBy(FName Name)
	{
		static const FRaised All[] = { { TEXT("dmg"), 24, 0xFF5A1A }, { TEXT("crt"), 21, 0xFFC83A }, { TEXT("spd"), 22, 0x4ADCFF }, { TEXT("cdr"), 25, 0xA070FF }, { TEXT("mpr"), 23, 0x7AB0FF }, { TEXT("arm"), 13, 0xC8D0E0 }, { TEXT("reg"), 14, 0x7AFFA0 }, { TEXT("lust"), 26, 0xFF4A5A },
			{ TEXT("a_str"), 16, 0xE8653A }, { TEXT("a_dex"), 17, 0x62D65A }, { TEXT("a_vit"), 18, 0xF0B040 }, { TEXT("a_ene"), 19, 0x5A8CFF }, { TEXT("a_lck"), 20, 0xC870FF }, { TEXT("str"), 16, 0xE8653A }, { TEXT("dex"), 17, 0x62D65A }, { TEXT("vit"), 18, 0xF0B040 }, { TEXT("ene"), 19, 0x5A8CFF }, { TEXT("lck"), 20, 0xC870FF } };
		return Algo::FindByPredicate(All, [Name](const FRaised& Each) { return Name == Each.Name; });
	}

	FLinearColor Shade(uint32 Code) { return FLinearColor(FColor((Code >> 16) & 255, (Code >> 8) & 255, Code & 255)); }
}

AAshenSigil::AAshenSigil()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Strokes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Strokes"));
	RootComponent = Strokes;
	Strokes->SetNumCustomDataFloats(5);
	Strokes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Strokes->SetCanEverAffectNavigation(false);
	Strokes->SetCastShadow(false);
	Strokes->bAffectDynamicIndirectLighting = false;
	Strokes->SetMobility(EComponentMobility::Movable);
}

int32 AAshenSigil::RuneOf(FName InElement)
{
	static const TCHAR* Names[] = { TEXT("Fire"), TEXT("Ice"), TEXT("Water"), TEXT("Lightning"), TEXT("Earth"), TEXT("Wind"), TEXT("Blade"), TEXT("Arcane"), TEXT("Shadow"), TEXT("Primal"), TEXT("Holy"), TEXT("Nature"), TEXT("Death") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		if (InElement == Names[Index])
		{
			return Index;
		}
	}
	return 13;
}

static AAshenSigil* Trace(UWorld* World, const FVector& At)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Light = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_RuneLight.M_RuneLight"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	AAshenSigil* Made = World && Plane && Light ? World->SpawnActor<AAshenSigil>(At, FRotator::ZeroRotator) : nullptr;
	if (Made)
	{
		UInstancedStaticMeshComponent* Drawn = Cast<UInstancedStaticMeshComponent>(Made->GetRootComponent());
		Drawn->SetStaticMesh(Plane);
		Drawn->SetMaterial(0, Light);
	}
	return Made;
}

AAshenSigil* AAshenSigil::Cast(AActor* InUnder, const FString& Kind, FName InElement, const FString& Skill, int32 Tier, float Seconds, const FRotator& Way, const TArray<FName>& InRaises)
{
	AAshenSigil* Made = InUnder ? Trace(InUnder->GetWorld(), InUnder->GetActorLocation()) : nullptr;
	if (Made)
	{
		Made->Under = InUnder;
		Made->Figure = FigureOf(Kind);
		Made->Element = InElement;
		Made->Raises = InRaises;
		int32 Sum = 7;
		for (const TCHAR Each : Skill)
		{
			Sum = int32(uint32(Sum) * 31u + uint32(Each));
		}
		Made->Hash = FMath::Abs(Sum % 97);
		const float Sizes[] = { 1.f, 1.35f, 1.75f };
		Made->Wider = Sizes[FMath::Clamp(Tier, 0, 2)];
		Made->Lasts = Seconds;
		Made->Yaw = FMath::DegreesToRadians(Way.Yaw);
	}
	return Made;
}

AAshenSigil* AAshenSigil::Mark(UWorld* World, const FVector& Ground, float InRadius, float Seconds, bool bInWeakens, float InWorse)
{
	AAshenSigil* Made = Trace(World, Ground);
	if (Made)
	{
		Made->Use = EUse::Mark;
		Made->Radius = InRadius;
		Made->Lasts = Seconds;
		Made->bWeakens = bInWeakens;
		Made->Worse = InWorse;
	}
	return Made;
}

AAshenSigil* AAshenSigil::Crown(ACharacter* Over)
{
	AAshenSigil* Made = Over ? Trace(Over->GetWorld(), Over->GetActorLocation()) : nullptr;
	if (Made)
	{
		Made->Use = EUse::Crown;
		Made->Under = Over;
		Made->Lasts = 1.0e9f;
	}
	return Made;
}

void AAshenSigil::Stroke(const FVector& A, const FVector& B, const FVector& Up, float Wide, const FLinearColor& Colour, float Light)
{
	const FVector Along = B - A;
	const double Long = Along.Size();
	if (Long < 0.05 || Light < 0.01f)
	{
		return;
	}
	// The card is wider than the stroke, for the glow about it.
	const double Glow = FMath::Max(Wide * 2.6, 3.0);
	Laid.Add(FTransform(FRotationMatrix::MakeFromXZ(Along / Long, Up).ToQuat(), (A + B) / 2.0, FVector((Long + Glow * 2.0) / 100.0, Glow * 2.0 / 100.0, 1.0)));
	Painted.Append({ Colour.R * Light, Colour.G * Light, Colour.B * Light, float((Long + Glow * 2.0) / (Glow * 2.0)), float(Wide / Glow) });
}

void AAshenSigil::Line(double X0, double Y0, double X1, double Y1, float Wide, const FLinearColor& Colour, float Light)
{
	const FVector At = GetActorLocation();
	const double K = Unit * Wider;
	Stroke(At + FVector(X0 * K, Y0 * K, 0.0), At + FVector(X1 * K, Y1 * K, 0.0), FVector::UpVector, Wide * Unit * 0.5f * FMath::Sqrt(Wider), Colour, Light);
}

void AAshenSigil::Poly(double X, double Y, double R, int32 Sides, double Turn, float Wide, const FLinearColor& Colour, float Light)
{
	for (int32 I = 0; I < Sides; ++I)
	{
		const double A = Turn + UE_DOUBLE_TWO_PI * I / Sides, B = Turn + UE_DOUBLE_TWO_PI * (I + 1) / Sides;
		Line(X + FMath::Cos(A) * R, Y + FMath::Sin(A) * R, X + FMath::Cos(B) * R, Y + FMath::Sin(B) * R, Wide, Colour, Light);
	}
}

void AAshenSigil::Rune(double X, double Y, double Size, int32 Which, double Turn, const FLinearColor& Colour, float Light)
{
	const double C = FMath::Cos(Turn), S = FMath::Sin(Turn);
	for (const FVector4f& Each : RuneStrokes[Which % RuneStrokes.Num()])
	{
		auto Lie = [&](double U, double V) { return FVector2D(X + (U * C - V * S) * Size, Y + (U * S + V * C) * Size); };
		const FVector2D A = Lie(Each.X, Each.Y), B = Lie(Each.Z, Each.W);
		Line(A.X, A.Y, B.X, B.Y, Size * 0.62f, Colour, Light);
	}
}

void AAshenSigil::DrawCast(double T)
{
	const float U = FMath::Min(1.f, Age / Lasts), A = FMath::Sin(FMath::Min(1.f, U * 1.3f) * UE_PI);
	if (A <= 0.02f)
	{
		return;
	}
	const FAshenLook Look = FAshenLook::Of(Element);
	const FLinearColor C1 = Look.Main, C2 = Look.Second, White(1.f, 0.97f, 0.9f);
	const int32 Own = RuneOf(Element), Sp = Hash % 3 + 1;
	const double Way = Hash % 2 ? 1.0 : -1.0, Fa = Yaw, Fx = FMath::Cos(Fa), Fy = FMath::Sin(Fa), Px = -Fy, Py = Fx;
	const double Gr = 0.55 + 0.45 * FMath::Min(1.0, A * 1.6);
	const float E = 1.2f * A, G = 0.9f * A;
	constexpr double Tau = UE_DOUBLE_TWO_PI, Quarter = 1.5708;
	auto Round = [&](int32 Count, double R, double Turn, double Size, TFunctionRef<int32(int32)> Which, const FLinearColor& Colour, float Light)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			const double Angle = Turn + I * Tau / Count;
			Rune(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, Size, Which(I), Angle + Quarter, Colour, Light);
		}
	};
	if (Figure == TEXT("strike"))
	{
		// Two crossed cuts, with blade runes before you.
		const double L = 30.0 * Gr;
		for (const double S : { -1.0, 1.0 })
		{
			const double X = FMath::Cos(Fa + S * 0.6), Y = FMath::Sin(Fa + S * 0.6);
			Line(-X * L, -Y * L, X * L, Y * L, 1.1f, C2, E);
		}
		Poly(0, 0, 14, 24, T, 0.5f, C1, G);
		for (int32 I = -1; I <= 1; ++I)
		{
			const double Angle = Fa + I * 0.42;
			Rune(FMath::Cos(Angle) * 36.0, FMath::Sin(Angle) * 36.0, 1.1, 6, Angle + Quarter, C1, E);
		}
		Rune(0, 0, 1.5, Own, Fa + Quarter, C2, E);
	}
	else if (Figure == TEXT("bolt"))
	{
		// An arrowhead pointing where you aim, runes along its shaft.
		const double Tx = Fx * 44.0 * Gr, Ty = Fy * 44.0 * Gr;
		Line(-Fx * 20.0, -Fy * 20.0, Tx, Ty, 0.8f, C2, E);
		for (const double S : { -1.0, 1.0 })
		{
			Line(Tx, Ty, Tx - Fx * 14.0 + Px * S * 11.0, Ty - Fy * 14.0 + Py * S * 11.0, 0.9f, C2, E);
		}
		for (int32 I = 0; I < 3; ++I)
		{
			const double D = -8.0 + I * 13.0;
			Rune(Fx * D + Px * 9.0, Fy * D + Py * 9.0, 0.95, (Own + Hash + I * 5) % 16, Fa + Quarter, C1, G);
			Rune(Fx * D - Px * 9.0, Fy * D - Py * 9.0, 0.95, (Own + Hash + I * 3 + 2) % 16, Fa + Quarter, C1, G);
		}
		Poly(0, 0, 20, 20, T * 0.5, 0.45f, C1, G * 0.7f);
	}
	else if (Figure == TEXT("ward"))
	{
		// A figure of six sides with the Ward rune at its heart.
		Poly(0, 0, 30.0 * Gr, 5 + Sp, T * 0.2 * Way, 0.9f, C2, E);
		Poly(0, 0, 24.0 * Gr, 6, T * 0.2 + 0.5236, 0.45f, C1, G);
		Round(6, 30.0 * Gr, T * 0.2, 1.05, [&](int32 I) { return (Own + Hash + I * 3) % 16; }, C1, E);
		Rune(0, 0, 2.0, 13, 0.0, White, E);
	}
	else if (Figure == TEXT("mend"))
	{
		// A bloom of petals about the Life rune.
		const int32 Petals = 4 + Sp;
		for (int32 I = 0; I < Petals; ++I)
		{
			const double Angle = T * 0.3 * Way + I * Tau / Petals;
			Poly(FMath::Cos(Angle) * 14.0 * Gr, FMath::Sin(Angle) * 14.0 * Gr, 12.0 * Gr, 14, 0.0, 0.4f, C1, G);
		}
		Poly(0, 0, 28.0 * Gr, 30, 0.0, 0.6f, C2, E);
		Round(6, 34.0 * Gr, T * 0.3 + Tau / 12.0, 0.9, [](int32 I) { return I % 2 ? 11 : 14; }, C1, G);
		Rune(0, 0, 1.8, 14, 0.0, White, E);
	}
	else if (Figure == TEXT("emp"))
	{
		// Two turning squares, and in the middle the rune of whatever is raised.
		Poly(0, 0, 26.0 * Gr, 4, T * 0.5, 0.8f, C2, E);
		Poly(0, 0, 26.0 * Gr, 4, T * 0.5 + 0.785, 0.8f, C1, E);
		Poly(0, 0, 15.0 * Gr, 4, -T * 0.6, 0.45f, C1, G);
		Round(4, 34.0 * Gr, -T * 0.3 + 0.4, 1.0, [&](int32 I) { return 16 + (I * 3 + Own + Hash) % 8; }, C1, G);
		TArray<int32> Shown;
		for (const FName Each : Raises)
		{
			if (const FRaised* Found = RaisedBy(Each); Found && Shown.Num() < 4)
			{
				Shown.AddUnique(Found->Rune);
			}
		}
		if (Shown.Num() < 2)
		{
			Rune(0, 0, 1.8, Shown.Num() ? Shown[0] : Own, 0.0, White, E);
		}
		else
		{
			const double R = Shown.Num() == 2 ? 7.5 : 9.5;
			for (int32 I = 0; I < Shown.Num(); ++I)
			{
				const double Angle = T * 0.15 + I * Tau / Shown.Num();
				Rune(FMath::Cos(Angle) * R, FMath::Sin(Angle) * R, Shown.Num() == 2 ? 1.35 : 1.15, Shown[I], 0.0, White, E);
			}
		}
	}
	else if (Figure == TEXT("curse"))
	{
		// An eye, with the Shadow rune for its pupil.
		const double L = 30.0 * Gr;
		for (const double S : { -1.0, 1.0 })
		{
			FVector2D Last;
			for (int32 I = 0; I <= 10; ++I)
			{
				const double V = I / 5.0 - 1.0, W = (1.0 - V * V) * 12.0 * Gr;
				const FVector2D Next(Fx * V * L + Px * W * S, Fy * V * L + Py * W * S);
				if (I)
				{
					Line(Last.X, Last.Y, Next.X, Next.Y, 0.7f, C2, E);
				}
				Last = Next;
			}
			Rune(Px * S * 24.0 * Gr, Py * S * 24.0 * Gr, 0.9, 12, Fa + Quarter, C1, G);
		}
		Poly(0, 0, 8.0 * Gr, 14, T, 0.5f, C1, E);
		Rune(0, 0, 1.1, 8, Fa + Quarter, White, E);
	}
	else if (Figure == TEXT("summon"))
	{
		// Five sides, a rune on every point, and Death or Growth within.
		Poly(0, 0, 30.0 * Gr, 5, T * 0.15 - Quarter, 0.8f, C2, E);
		Poly(0, 0, 36.0 * Gr, 40, 0.0, 0.4f, C1, G);
		Round(5, 30.0 * Gr, T * 0.15 - Quarter, 1.05, [&](int32 I) { return (I * 5 + Own + Hash) % 16; }, C1, E);
		Rune(0, 0, 1.9, Element == TEXT("Nature") ? 11 : 12, 0.0, White, E);
	}
	else
	{
		// A double circle with spokes, and eight runes turning about it.
		Poly(0, 0, 30.0 * Gr, 36, T * 0.3, 0.7f, C2, E);
		Poly(0, 0, 22.0 * Gr, 32, -T * 0.3, 0.45f, C1, G);
		const int32 Spokes = 6 + Sp * 2;
		for (int32 I = 0; I < Spokes; ++I)
		{
			const double Angle = T * 0.25 * Way + I * Tau / Spokes;
			Line(FMath::Cos(Angle) * 8.0, FMath::Sin(Angle) * 8.0, FMath::Cos(Angle) * 21.0 * Gr, FMath::Sin(Angle) * 21.0 * Gr, 0.4f, C1, G);
		}
		Round(8, 36.0 * Gr, -T * 0.4 + Tau / 16.0, 1.0, [&](int32 I) { return (Own + Hash + I * 2) % 16; }, C1, E);
		Rune(0, 0, 1.7, Own, T * 0.3, C2, E);
	}
}

void AAshenSigil::DrawMark(double T)
{
	const float Written = FMath::Min(1.f, Age / 0.45f), A = Written * FMath::Min(1.f, Lasts - Age), Hot = 1.f + Eye * 0.8f;
	const double R = Radius / Unit;
	const FLinearColor Orange = Shade(0xFF8A3A), Pale = Shade(0xFFD08A), Dark = Shade(0x6A2A10);
	constexpr double Tau = UE_DOUBLE_TWO_PI;
	Poly(0, 0, R - 2.0, 48, 0.0, 0.5f, Dark, 0.5f * A);
	for (int32 I = 0; I < FMath::CeilToInt(48 * Written); ++I)
	{
		const double B0 = -1.5708 + I / 48.0 * Tau, B1 = B0 + Tau / 48.0;
		Line(FMath::Cos(B0) * R, FMath::Sin(B0) * R, FMath::Cos(B1) * R, FMath::Sin(B1) * R, 1.3f, Orange, 1.4f * A * Hot);
	}
	Poly(0, 0, R * 0.82, 40, T * 0.18, 0.6f, Orange, 0.9f * A * Hot);
	for (int32 I = 0; I < 8; ++I)
	{
		if (Written >= I / 8.f)
		{
			const double Angle = -T * 0.25 + I / 8.0 * Tau;
			Rune(FMath::Cos(Angle) * R * 0.91, FMath::Sin(Angle) * R * 0.91, 0.85, (I * 3 + 7) % 16, Angle + 1.5708, Orange, 1.3f * A * Hot);
		}
	}
	// A hunter's sight: four ticks that close in a little while something stands inside, about an open eye.
	const double In = R * (0.62 - 0.08 * Eye);
	for (int32 I = 0; I < 4; ++I)
	{
		const double Angle = I * 1.5708 + T * 0.05;
		Line(FMath::Cos(Angle) * R * 0.78, FMath::Sin(Angle) * R * 0.78, FMath::Cos(Angle) * In, FMath::Sin(Angle) * In, 1.4f, Pale, 1.5f * A * Hot);
	}
	for (const double S : { -1.0, 1.0 })
	{
		FVector2D Last;
		for (int32 I = 0; I <= 12; ++I)
		{
			const double V = I / 6.0 - 1.0;
			const FVector2D Next(V * R * 0.38, (1.0 - V * V) * R * (0.13 + 0.07 * Eye) * S);
			if (I)
			{
				Line(Last.X, Last.Y, Next.X, Next.Y, 1.f, Pale, 1.3f * A * Hot);
			}
			Last = Next;
		}
	}
	Poly(0, 0, R * 0.09, 14, 0.0, 1.f, Pale, (1.2f + Eye) * A);
}

void AAshenSigil::DrawCrown(double T)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const ACharacter* Hero = ::Cast<ACharacter>(Under.Get());
	if (!Camera || !Hero || Hero->IsHidden())
	{
		return;
	}
	TArray<const FRaised*> Shown;
	for (const FName Each : Blessings)
	{
		const FRaised* Found = RaisedBy(Each);
		if (Found && Shown.Num() < 4 && !Shown.ContainsByPredicate([Found](const FRaised* Other) { return Other->Rune == Found->Rune; }))
		{
			Shown.Add(Found);
		}
	}
	const FVector Right = Camera->GetCameraRotation().RotateVector(FVector::RightVector), Toward = -Camera->GetCameraRotation().Vector(), Up = FVector::UpVector;
	for (int32 I = 0; I < Shown.Num(); ++I)
	{
		constexpr double Size = 2.3;
		const FVector At = Hero->GetActorLocation() + Right * ((I - (Shown.Num() - 1) / 2.0) * 27.0) + Up * (Hero->GetSimpleCollisionHalfHeight() + 42.0 + FMath::Sin(T * 2.2 + I * 1.3) * 4.0);
		const FLinearColor Colour = Shade(Shown[I]->Colour);
		for (const FVector4f& Each : RuneStrokes[Shown[I]->Rune % RuneStrokes.Num()])
		{
			Stroke(At + (Right * Each.X - Up * Each.Y) * Size, At + (Right * Each.Z - Up * Each.W) * Size, Toward, 0.75f, Colour, 1.25f * (0.75f + 0.25f * FMath::Sin(T * 3.0 + I)));
		}
	}
}

void AAshenSigil::Show()
{
	const int32 Before = Strokes->GetInstanceCount();
	if (Before != Laid.Num())
	{
		Strokes->ClearInstances();
		if (Laid.Num())
		{
			Strokes->AddInstances(Laid, false, true);
		}
	}
	else if (Laid.Num())
	{
		Strokes->BatchUpdateInstancesTransforms(0, Laid, true, false, true);
	}
	for (int32 Index = 0; Index < Laid.Num(); ++Index)
	{
		Strokes->SetCustomData(Index, MakeArrayView(Painted.GetData() + Index * 5, 5), false);
	}
	Strokes->MarkRenderStateDirty();
}

void AAshenSigil::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Lasts || (Use != EUse::Mark && !Under.IsValid()))
	{
		Destroy();
		return;
	}
	if (Use == EUse::Cast)
	{
		// On whatever ground is under them.
		const FVector From = Under->GetActorLocation();
		const double Low = Under->GetSimpleCollisionHalfHeight();
		FHitResult Ground;
		const bool bFound = GetWorld()->LineTraceSingleByObjectType(Ground, From, From - FVector(0.0, 0.0, Low + 220.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		SetActorLocation(bFound ? Ground.ImpactPoint + FVector(0.0, 0.0, 5.0) : From - FVector(0.0, 0.0, Low - 5.0));
	}
	Laid.Reset();
	Painted.Reset();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Use == EUse::Cast)
	{
		DrawCast(Now);
	}
	else if (Use == EUse::Crown)
	{
		DrawCrown(Now);
	}
	else
	{
		Eye = FMath::Max(0.f, Eye - DeltaSeconds * 3.f);
		// Whatever stands in it is marked, and stays so a moment after it leaves.
		const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
		for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, GetActorLocation() + FVector(0.0, 0.0, 90.0), Radius))
		{
			if (UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>())
			{
				Monster->Vulnerable = FMath::Max(Monster->Vulnerable, 1.5f);
				Monster->VulnerableBy = FMath::Max(Monster->VulnerableBy, Worse);
				Monster->Weak = bWeakens ? FMath::Max(Monster->Weak, 1.5f) : Monster->Weak;
				Eye = 1.f;
			}
		}
		DrawMark(Now);
	}
	Show();
}
