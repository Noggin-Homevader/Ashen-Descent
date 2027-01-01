#include "AshenDrape.h"

#include "AshenWear.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

UAshenCape::UAshenCape(const FObjectInitializer& Init) : Super(Init)
{
	PrimaryComponentTick.bCanEverTick = false;
	bUseAsyncCooking = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
}

FVector UAshenCape::Hung(int32 I, int32 J) const
{
	// The figure faces +Y with its left at +X. The top edge goes round behind the neck from shoulder to shoulder.
	const float U = 2.f * I / (Wide - 1) - 1.f, V = float(J) / (Tall - 1), Round = U * FMath::DegreesToRadians(98.f);
	const float Half = 23.f + Long * 0.21f * V;
	const float Fold = FMath::Cos(U * UE_PI * 4.f) * (1.1f + 2.4f * V);
	const FVector Top(21.5f * FMath::Sin(Round), -12.5f * FMath::Cos(Round) - 1.f, 149.f - 5.f * U * U);
	const FVector Low(Half * FMath::Sin(U * FMath::DegreesToRadians(FMath::Lerp(98.f, 74.f, V))), -12.f - 9.f * V - 9.f * (1.f - U * U) * FMath::Min(V * 5.f, 1.f), 149.f - 5.f * U * U - Long * V);
	return FMath::Lerp(Top, Low, FMath::SmoothStep(0.f, 0.16f, V)) - FVector(0.f, Fold * FMath::Min(0.35f + V * 5.f, 1.f), 0.f);
}

void UAshenCape::Cut(float Length)
{
	if (FMath::IsNearlyEqual(Length, Long))
	{
		return;
	}
	Long = Length;
	bFresh = true;
	Ties.Reset();
	auto Tie = [this](int32 I, int32 J, int32 K, int32 L, float Pull)
	{
		if (K >= 0 && K < Wide && L < Tall)
		{
			Ties.Add({ J * Wide + I, L * Wide + K, static_cast<float>(FVector::Dist(Hung(I, J), Hung(K, L))), Pull });
		}
	};
	for (int32 J = 0; J < Tall; ++J)
	{
		for (int32 I = 0; I < Wide; ++I)
		{
			Tie(I, J, I, J + 1, 1.f);
			Tie(I, J, I + 1, J, 0.9f);
			Tie(I, J, I + 1, J + 1, 0.35f);
			Tie(I, J, I - 1, J + 1, 0.35f);
			Tie(I, J, I + 2, J, 0.10f);
			Tie(I, J, I, J + 2, 0.22f);
		}
	}
}

void UAshenCape::Dye(const FLinearColor& Cloth, const FLinearColor& Trim)
{
	if (!Paint)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_Cape.M_Cape"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Paint = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	}
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Cloth"), Cloth);
		Paint->SetVectorParameterValue(TEXT("Trim"), Trim);
		SetMaterial(0, Paint);
	}
}

void UAshenCape::Fall(const FTransform& Body, const TArray<FAshenRod>& Rods, float Pressed, float DeltaTime)
{
	if (Long <= 0.f || !GetWorld())
	{
		return;
	}
	const FTransform Space = GetComponentTransform();
	const FTransform Out = Body * Space;
	const int32 Count = Wide * Tall;
	// Sent elsewhere at a step, it does not stream across the country after its wearer.
	if (!bFresh && Pins.Num() && FVector::Dist(Pins[Wide / 2], Out.TransformPosition(Hung(Wide / 2, 0))) > 160.0)
	{
		bFresh = true;
	}
	const bool bSettle = bFresh;
	if (bFresh)
	{
		bFresh = false;
		Now.SetNum(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Now[Index] = Out.TransformPosition(Hung(Index % Wide, Index / Wide));
		}
		Was = Now;
		Pins.SetNum(Wide);
		for (int32 I = 0; I < Wide; ++I)
		{
			Pins[I] = Now[I];
		}
	}
	struct FSolid { FVector A, Way; double Whole, Thick; };
	TArray<FSolid, TInlineAllocator<16>> Solids;
	const double Size = Space.GetScale3D().Z;
	for (const FAshenRod& Rod : Rods)
	{
		const FVector A = Space.TransformPosition(Rod.A), B = Space.TransformPosition(Rod.B);
		Solids.Add({ A, B - A, FMath::Max(FVector::DistSquared(A, B), 1.0), Rod.Thick * Size });
	}
	// What is slung on the back lies over it: nothing of the cape above the waist stands out past that.
	const FVector Behind = Out.TransformVectorNoScale(FVector(0.0, -1.0, 0.0)).GetSafeNormal(), Held = Out.TransformPosition(FVector(0.0, -Pressed, 120.0));
	const bool bHeld = Pressed > 0.f;
	const double Waist = Out.TransformPosition(FVector(0.0, 0.0, 84.0)).Z, Ground = Space.TransformPosition(FVector(0.0, 0.0, 2.0)).Z;

	const float Whole = bSettle ? 0.75f : FMath::Min(DeltaTime, 0.05f);
	const int32 Steps = bSettle ? 45 : FMath::Clamp(FMath::CeilToInt(Whole * 60.f), 1, 3);
	const double H = Whole / Steps;
	const TArray<FVector> From = Pins;
	if (H < 0.0005)
	{
		return;
	}
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		Clock += H;
		const FVector Air(FMath::Sin(Clock * 0.7) * 34.0 + FMath::Sin(Clock * 2.3) * 14.0, FMath::Cos(Clock * 0.53) * 30.0, 0.0);
		const double Keeps = FMath::Exp(-2.1 * H);
		for (int32 Index = Wide; Index < Count; ++Index)
		{
			// A light flutter runs down it, stronger the faster the air goes by.
			FVector Speed = (Now[Index] - Was[Index]) / H;
			const FVector Past = Air - Speed;
			const double Flap = FMath::Min(Past.Size() * 0.55, 330.0) * FMath::Sin(Clock * 9.0 - (Index / Wide) * 0.55 + (Index % Wide) * 0.35);
			Speed = Air + (Speed - Air) * Keeps + (FVector(0.0, 0.0, -980.0) + Behind * Flap) * H;
			Was[Index] = Now[Index];
			Now[Index] += Speed.GetClampedToMaxSize(1400.0) * H;
		}
		for (int32 I = 0; I < Wide; ++I)
		{
			Pins[I] = FMath::Lerp(From[I], Out.TransformPosition(Hung(I, 0)), double(Step + 1) / Steps);
			Now[I] = Was[I] = Pins[I];
		}
		for (int32 Pass = 0; Pass < 9; ++Pass)
		{
			for (const FTie& Each : Ties)
			{
				FVector Apart = Now[Each.B] - Now[Each.A];
				const double Is = Apart.Size();
				if (Is < 0.001)
				{
					continue;
				}
				const bool bA = Each.A >= Wide, bB = Each.B >= Wide;
				Apart *= (Is - Each.Rest * Size) / Is * Each.Pull * (bA && bB ? 0.5 : 1.0);
				Now[Each.A] += bA ? Apart : FVector::ZeroVector;
				Now[Each.B] -= bB ? Apart : FVector::ZeroVector;
			}
			if (Pass % 3 != 2)
			{
				continue;
			}
			for (int32 Index = Wide; Index < Count; ++Index)
			{
				FVector& Point = Now[Index];
				for (const FSolid& Each : Solids)
				{
					const FVector On = Each.A + Each.Way * FMath::Clamp(FVector::DotProduct(Point - Each.A, Each.Way) / Each.Whole, 0.0, 1.0);
					const FVector Off = Point - On;
					if (const double Far = Off.SizeSquared(); Far < FMath::Square(Each.Thick))
					{
						// Cloth never goes round to the front of what it has been pressed against: it is let out behind.
						const FVector Way = (Off.GetSafeNormal() + Behind * 0.35).GetSafeNormal();
						Point = On + Way * Each.Thick;
						Was[Index] = FMath::Lerp(Was[Index], Point, 0.25);
					}
				}
				if (bHeld && Point.Z > Waist)
				{
					const double Past = FVector::DotProduct(Point - Held, Behind);
					Point -= Behind * FMath::Max(Past, 0.0);
				}
				Point.Z = FMath::Max(Point.Z, Ground);
			}
		}
	}
	Draw(Space);
}

void UAshenCape::Draw(const FTransform& Space)
{
	// Twice as fine as it is reckoned, so that the folds are round.
	constexpr int32 RX = (Wide - 1) * 2 + 1, RY = (Tall - 1) * 2 + 1;
	TArray<FVector> Coarse;
	Coarse.SetNumUninitialized(Wide * Tall);
	for (int32 Index = 0; Index < Coarse.Num(); ++Index)
	{
		Coarse[Index] = Space.InverseTransformPosition(Now[Index]);
	}
	auto Mid = [](const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3) { return (P1 + P2) * 0.5625 - (P0 + P3) * 0.0625; };
	TArray<FVector> Points, Normals;
	Points.SetNumUninitialized(RX * RY);
	Normals.SetNumUninitialized(RX * RY);
	auto At = [&Coarse](int32 I, int32 J) -> const FVector& { return Coarse[FMath::Clamp(J, 0, Tall - 1) * Wide + FMath::Clamp(I, 0, Wide - 1)]; };
	for (int32 J = 0; J < Tall; ++J)
	{
		for (int32 X = 0; X < RX; ++X)
		{
			const int32 I = X / 2;
			Points[J * 2 * RX + X] = X % 2 ? Mid(At(I - 1, J), At(I, J), At(I + 1, J), At(I + 2, J)) : At(I, J);
		}
	}
	auto Row = [&Points](int32 J, int32 X) -> const FVector& { return Points[FMath::Clamp(J, 0, Tall - 1) * 2 * RX + X]; };
	for (int32 J = 0; J < Tall - 1; ++J)
	{
		for (int32 X = 0; X < RX; ++X)
		{
			Points[(J * 2 + 1) * RX + X] = Mid(Row(J - 1, X), Row(J, X), Row(J + 1, X), Row(J + 2, X));
		}
	}
	TArray<FVector2D> Spread, Lengths;
	TArray<FLinearColor> Shade;
	Shade.SetNumUninitialized(RX * RY);
	const bool bNew = !GetProcMeshSection(0);
	for (int32 Y = 0; Y < RY; ++Y)
	{
		for (int32 X = 0; X < RX; ++X)
		{
			const FVector& L = Points[Y * RX + FMath::Max(X - 1, 0)], & R = Points[Y * RX + FMath::Min(X + 1, RX - 1)], & U = Points[FMath::Max(Y - 1, 0) * RX + X], & D = Points[FMath::Min(Y + 1, RY - 1) * RX + X];
			// Outward is away from the wearer's back.
			const FVector Out = FVector::CrossProduct(D - U, R - L).GetSafeNormal(UE_SMALL_NUMBER, FVector(0.0, -1.0, 0.0));
			Normals[Y * RX + X] = Out;
			// How deep in a fold it lies.
			const double Deep = FVector::DotProduct((L + R) * 0.5 - Points[Y * RX + X], Out);
			Shade[Y * RX + X] = FLinearColor(FMath::Clamp(0.5 + Deep * 0.55, 0.0, 1.0), 0.f, 0.f, 1.f);
		}
	}
	const TArray<FProcMeshTangent> None;
	const TArray<FVector2D> Empty;
	if (!bNew)
	{
		UpdateMeshSection_LinearColor(0, Points, Normals, Empty, Shade, None);
		return;
	}
	TArray<int32> Faces;
	for (int32 Y = 0; Y < RY; ++Y)
	{
		for (int32 X = 0; X < RX; ++X)
		{
			Spread.Add(FVector2D(double(X) / (RX - 1), double(Y) / (RY - 1)));
			if (X + 1 < RX && Y + 1 < RY)
			{
				const int32 A = Y * RX + X, B = A + 1, C = A + RX, E = C + 1;
				Faces.Append({ A, B, C, B, E, C });
			}
		}
	}
	CreateMeshSection_LinearColor(0, Points, Faces, Normals, Spread, Shade, None, false);
	if (Paint)
	{
		SetMaterial(0, Paint);
	}
}

// ---- straps

namespace
{
	struct FGirth { const TCHAR* File; float Hip[24], Across[24]; };
	const FGirth Girths[] = {
#include "AshenGirth.inl"
	};

	enum EStuff { Hide = 1, Iron = 2, Gilt = 3 };

	/** Bands laid point by point, with their faces sorted out as they go. */
	struct FBands
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> Kind, Chance, Pattern, None;
		TArray<int32> Faces;

		void Face(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out, EStuff Stuff, double U0, double U1, double V0, double V1, double Dark = 1.0)
		{
			const int32 First = Points.Num();
			Points.Append({ A, B, C, D });
			for (int32 Index = 0; Index < 4; ++Index)
			{
				Normals.Add(Out);
				Kind.Add(FVector2D(Stuff, Dark));
				Chance.Add(FVector2D(0.0, 0.42));
			}
			Pattern.Append({ FVector2D(U0, V0) / 100.0, FVector2D(U1, V0) / 100.0, FVector2D(U1, V1) / 100.0, FVector2D(U0, V1) / 100.0 });
			if (FVector::DotProduct(FVector::CrossProduct(C - A, B - A), Out) > 0.0)
			{
				Faces.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
			}
			else
			{
				Faces.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
			}
		}

		/** A strap through the points, each with its outward way; Up is across the strap. */
		void Strap(const TArray<FVector>& Way, const TArray<FVector>& Outs, const FVector& Up, float Width, float Thick, EStuff Stuff)
		{
			double Gone = 0.0;
			for (int32 Index = 0; Index + 1 < Way.Num(); ++Index)
			{
				const FVector Along = (Way[Index + 1] - Way[Index]);
				const double Step = Along.Size();
				if (Step < 0.05)
				{
					continue;
				}
				const FVector O0 = Outs[Index] * Thick, O1 = Outs[Index + 1] * Thick;
				const FVector W0 = (Up - Along.GetSafeNormal() * FVector::DotProduct(Up, Along.GetSafeNormal())).GetSafeNormal() * Width * 0.5;
				const FVector Out = (Outs[Index] + Outs[Index + 1]).GetSafeNormal();
				const FVector& A = Way[Index], & B = Way[Index + 1];
				Face(A - W0 + O0, B - W0 + O1, B + W0 + O1, A + W0 + O0, Out, Stuff, Gone, Gone + Step, 0.0, Width);
				Face(A + W0, B + W0, B + W0 + O1, A + W0 + O0, W0.GetSafeNormal(), Stuff, Gone, Gone + Step, Width, Width + Thick, 0.96);
				Face(A - W0, B - W0, B - W0 + O1, A - W0 + O0, -W0.GetSafeNormal(), Stuff, Gone, Gone + Step, 0.0, Thick, 0.7);
				Gone += Step;
			}
		}

		void Block(const FVector& Mid, const FVector& X, const FVector& Y, const FVector& Z, EStuff Stuff)
		{
			for (int32 Side = 0; Side < 6; ++Side)
			{
				const FVector Out = (Side < 2 ? X : Side < 4 ? Y : Z) * (Side % 2 ? -1.0 : 1.0), P = Side < 2 ? Y : Side < 4 ? Z : X, Q = Side < 2 ? Z : Side < 4 ? X : Y;
				Face(Mid + Out - P - Q, Mid + Out + P - Q, Mid + Out + P + Q, Mid + Out - P + Q, Out.GetSafeNormal(), Stuff, 0.0, P.Size() * 2.0, 0.0, Q.Size() * 2.0);
			}
		}

		/** A buckle: a frame with its tongue. */
		void Buckle(const FVector& At, const FVector& Along, const FVector& Up, const FVector& Out, float Tall, float Long)
		{
			const FVector A = Along * Long * 0.5, U = Up * Tall * 0.5;
			for (const double Side : { -1.0, 1.0 })
			{
				Block(At + U * Side, A + Along * 0.35, Up * 0.38, Out * 0.42, Gilt);
				Block(At + A * Side, Along * 0.38, U, Out * 0.42, Gilt);
			}
			Block(At + Out * 0.35, A, Up * 0.22, Out * 0.22, Gilt);
		}
	};
}

UAshenStrap::UAshenStrap(const FObjectInitializer& Init) : Super(Init)
{
	PrimaryComponentTick.bCanEverTick = false;
	bUseAsyncCooking = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
}

void UAshenStrap::Girth(const TArray<FString>& Outfit, float (&Hip)[24], float (&Across)[24])
{
	for (int32 Index = 0; Index < 24; ++Index)
	{
		Hip[Index] = 11.f;
		Across[Index] = 15.f;
	}
	for (const FString& Name : Outfit)
	{
		for (const FGirth& Each : Girths)
		{
			if (Name == Each.File)
			{
				for (int32 Index = 0; Index < 24; ++Index)
				{
					Hip[Index] = FMath::Max(Hip[Index], Each.Hip[Index]);
					// What is worn on the legs is no part of the chest.
					Across[Index] = FMath::Max(Across[Index], Name.StartsWith(TEXT("al")) && !Name.StartsWith(TEXT("ale")) ? 0.f : Each.Across[Index]);
				}
			}
		}
	}
	// Leather drawn tight bridges the hollows, and does not follow every buckle beneath it.
	for (float* Row : { Hip, Across })
	{
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			float Was[24];
			FMemory::Memcpy(Was, Row, sizeof(Was));
			for (int32 Index = 0; Index < 24; ++Index)
			{
				const float A = Was[(Index + 23) % 24], B = Was[(Index + 1) % 24];
				// The chord between its neighbours, where that stands further out.
				Row[Index] = FMath::Max(Was[Index], 2.f * A * B * FMath::Cos(FMath::DegreesToRadians(15.f)) / FMath::Max(A + B, 1.f));
			}
		}
	}
}

void UAshenStrap::Dye(const FLinearColor& Leather, const FLinearColor& Metal)
{
	if (!Paint)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_Glove.M_Glove"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Paint = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	}
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Leather"), Leather);
		Paint->SetVectorParameterValue(TEXT("MetalC"), Metal);
		Paint->SetVectorParameterValue(TEXT("Trim"), Metal);
		SetMaterial(0, Paint);
	}
}

void UAshenStrap::Cut(const TArray<FString>& Outfit, const TArray<FHung>& Hung, bool bBelt, bool bBaldric, bool bCaped)
{
	ClearAllMeshSections();
	FBands Made;
	float Hip[24], Across[24];
	Girth(Outfit, Hip, Across);
	auto Even = [](const float (&Row)[24], double Degrees)
	{
		const double At = FMath::Fmod(Degrees + 720.0, 360.0) / 15.0;
		const int32 First = FMath::FloorToInt32(At) % 24;
		return FMath::Lerp(double(Row[First]), double(Row[(First + 1) % 24]), FMath::Frac(At));
	};
	// Round the hips, a little lower on the left where the sword's weight draws it down.
	auto Belt = [&](double Degrees, double Off)
	{
		const double Angle = FMath::DegreesToRadians(Degrees), R = Even(Hip, Degrees) + Off;
		const double X = FMath::Cos(Angle) * R;
		return FVector(X, FMath::Sin(Angle) * R - 1.0, 99.0 - 0.17 * X);
	};
	if (bBelt)
	{
		TArray<FVector> Way, Outs;
		for (int32 Index = 0; Index <= 48; ++Index)
		{
			const double At = Index * 7.5;
			Way.Add(Belt(At, 0.5));
			Outs.Add(FVector(FMath::Cos(FMath::DegreesToRadians(At)), FMath::Sin(FMath::DegreesToRadians(At)), 0.0));
		}
		Made.Strap(Way, Outs, FVector::UpVector, 4.2f, 0.55f, Hide);
		const FVector Front = Belt(97.0, 1.3), Along = (Belt(90.0, 1.3) - Belt(104.0, 1.3)).GetSafeNormal();
		Made.Buckle(Front, Along, FVector::UpVector, FVector::YAxisVector, 5.4f, 5.f);
		// The loose end, put through and hanging.
		const FVector End = Belt(72.0, 1.2);
		Made.Strap({ End, End + FVector(0.5, 0.6, -6.0), End + FVector(0.7, 0.4, -15.0) }, { FVector::YAxisVector, FVector::YAxisVector, FVector::YAxisVector }, FVector::XAxisVector, 3.2f, 0.4f, Hide);
		for (const FHung& Each : Hung)
		{
			const FVector Way_ = Each.Along.GetSafeNormal(), Out(Each.bLeft ? 1.0 : -1.0, 0.0, 0.0);
			// Two bands bound about the scabbard, and a strap from the belt to each: the short one ahead takes the weight, the long one behind sets the slant.
			struct FBand { double Down, From; };
			for (const FBand& Band : { FBand{ 7.0, 26.0 }, FBand{ FMath::Min(27.0, Each.Length * 0.36), -38.0 } })
			{
				const FVector Mid = Each.Mouth + Way_ * Band.Down, Side = FVector::CrossProduct(Way_, Out).GetSafeNormal();
				TArray<FVector> Ring, Faces;
				for (int32 Turn = 0; Turn <= 12; ++Turn)
				{
					const double Angle = Turn * UE_TWO_PI / 12.0;
					const FVector Off = Side * FMath::Cos(Angle) * 3.5 + Out * FMath::Sin(Angle) * 1.75;
					Ring.Add(Mid + Off);
					Faces.Add((Side * FMath::Cos(Angle) * 0.5 + Out * FMath::Sin(Angle)).GetSafeNormal());
				}
				Made.Strap(Ring, Faces, Way_, 2.8f, 0.45f, Hide);
				const FVector High = Belt(Each.bLeft ? Band.From : 180.0 - Band.From, 0.9), Low = Mid + Out * 1.3 + Side * (Band.From > 0.0 ? 1.0 : -1.0);
				const FVector Bow = (High + Low) * 0.5 + Out * 0.9 - FVector(0.0, 0.0, 0.7);
				Made.Strap({ High + FVector(0.0, 0.0, 2.2), High - FVector(0.0, 0.0, 1.5), Bow, Low }, { Out, Out, Out, Out }, FVector::CrossProduct((Low - High).GetSafeNormal(), Out), 2.5f, 0.45f, Hide);
				Made.Buckle(Bow + Out * 0.7, (Low - High).GetSafeNormal(), FVector::CrossProduct((Low - High).GetSafeNormal(), Out), Out, 3.2f, 2.6f);
				Made.Block(High + Out * 0.7, FVector(0.4, 0.0, 0.0), FVector(0.0, 0.8, 0.0), FVector(0.0, 0.0, 0.8), Gilt);
			}
		}
	}
	if (bBaldric)
	{
		// From over the right shoulder to the left hip.
		const FVector Mid(1.0, 0.0, 121.0), U(0.572, 0.0, -0.82), V(0.0, 1.0, 0.0), N(0.82, 0.0, 0.572);
		TArray<FVector> Way, Outs;
		auto Lay = [&]
		{
			if (Way.Num() > 1)
			{
				Made.Strap(Way, Outs, N, 4.6f, 0.55f, Hide);
			}
			Way.Reset();
			Outs.Reset();
		};
		for (int32 Index = 0; Index <= 48; ++Index)
		{
			const double At = Index * 7.5, Angle = FMath::DegreesToRadians(At);
			// Behind, a cape covers it.
			if (bCaped && FMath::Sin(Angle) < -0.12)
			{
				Lay();
				continue;
			}
			const FVector Out = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
			Way.Add(Mid + Out * (Even(Across, At) + 0.6));
			Outs.Add(Out);
		}
		Lay();
		const FVector Out = U * FMath::Cos(1.75) + V * FMath::Sin(1.75);
		Made.Buckle(Mid + Out * (Even(Across, 100.0) + 1.5), U, N, V, 5.8f, 5.2f);
	}
	if (Made.Points.Num())
	{
		CreateMeshSection_LinearColor(0, Made.Points, Made.Faces, Made.Normals, Made.Kind, Made.Chance, Made.Pattern, Made.None, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
		if (Paint)
		{
			SetMaterial(0, Paint);
		}
	}
}
