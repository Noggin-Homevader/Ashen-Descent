#include "AshenMeter.h"

#include "AshenSparks.h"

FAshenMeter& FAshenMeter::Of()
{
	static FAshenMeter Kept;
	return Kept;
}

void FAshenMeter::Clear()
{
	*this = FAshenMeter();
}

FString FAshenMeter::Count(float Amount)
{
	Amount *= Told;
	return Amount >= 1000000.f ? FString::Printf(TEXT("%.1fm"), Amount / 1000000.f) : Amount >= 10000.f ? FString::Printf(TEXT("%.1fk"), Amount / 1000.f)
		: Amount >= 10.f ? FString::Printf(TEXT("%.0f"), Amount) : FString::Printf(TEXT("%.1f"), Amount);
}

void FAshenMeter::Hit(const FVector& At, float Amount, double Now)
{
	const bool bTelling = bCrit;
	bCrit = false;
	if (Amount <= 0.f)
	{
		return;
	}
	// As in A.D, seven quiet seconds end a fight. What it came to stays up until the next begins.
	if (Now - Last > 7.0)
	{
		Live = Average = Peak = Total = Best = 0.f;
		Sources.Reset();
		Recent.Reset();
		Began = Now;
	}
	Last = Now;
	Total += Amount;
	Best = FMath::Max(Best, Amount);
	Recent.Add(FVector2d(Now, Amount));
	const FString Name = Cause.IsEmpty() ? FString(TEXT("Attack")) : Cause;
	FSource* Own = Sources.FindByPredicate([&Name](const FSource& Each) { return Each.Name == Name; });
	if (!Own)
	{
		Own = &Sources.Add_GetRef({ Name, CauseHue, 0.f });
	}
	Own->Total += Amount;
	Sources.StableSort([](const FSource& A, const FSource& B) { return A.Total > B.Total; });
	Word(At, Count(Amount) + (bTelling ? TEXT("!") : TEXT("")), bTelling ? FLinearColor(1.f, 0.72f, 0.1f) : CauseHue, Now, bTelling ? 21.f : 14.f);
}

void FAshenMeter::Hurt(const FVector& At, float Amount, double Now)
{
	if (Amount > 0.f)
	{
		Word(At, TEXT("-") + Count(Amount), FLinearColor(1.f, 0.16f, 0.1f), Now, 15.f);
	}
}

void FAshenMeter::Mend(const FVector& At, float Amount, double Now)
{
	// A trickle is gathered up and told once a second.
	Mended += Amount;
	if (Mended >= 0.1f && Now - MendAt > 0.9)
	{
		Word(At, TEXT("+") + Count(Mended), FLinearColor(0.36f, 0.9f, 0.36f), Now, 13.f);
		Mended = 0.f;
		MendAt = Now;
	}
}

void FAshenMeter::Word(const FVector& At, const FString& Text, const FLinearColor& Hue, double Now, float Size)
{
	if (Floats.Num() >= 48)
	{
		Floats.RemoveAt(0);
	}
	static const float Sides[] = { -0.35f, 0.4f, 0.05f, -0.8f, 0.85f, -0.1f };
	Floats.Add({ At, Text, Hue, Size, Now, Sides[Turn++ % UE_ARRAY_COUNT(Sides)] });
}

void FAshenMeter::Tick(double Now, float DeltaTime)
{
	// The clock of another place.
	if (Last > Now + 1.0)
	{
		Clear();
	}
	Floats.RemoveAll([Now](const FFloat& Each) { return Now - Each.Born > 1.1 || Now < Each.Born; });
	if (Total <= 0.f || Now - Last > 7.0)
	{
		Live = 0.f;
		return;
	}
	Lasted = FMath::Max(static_cast<float>(Last - Began), 1.f);
	Average = Total / Lasted;
	Recent.RemoveAll([Now](const FVector2d& Each) { return Now - Each.X > 3.0; });
	float Sum = 0.f;
	for (const FVector2d& Each : Recent)
	{
		Sum += Each.Y;
	}
	Live = Sum / FMath::Clamp(static_cast<float>(Now - Began), 1.f, 3.f);
	Peak = FMath::Max(Peak, Live);
}

FAshenCause::FAshenCause(const FString& Name, const FName& Element)
{
	FAshenMeter& Meter = FAshenMeter::Of();
	Was = Meter.Cause;
	WasHue = Meter.CauseHue;
	Meter.Cause = Name;
	// Pale enough to be read over anything, and still of its element.
	Meter.CauseHue = Element.IsNone() ? FLinearColor(1.f, 0.93f, 0.8f) : FMath::Lerp(FAshenLook::Of(Element).Main, FLinearColor::White, 0.35f);
	Meter.CauseHue.A = 1.f;
}

FAshenCause::~FAshenCause()
{
	FAshenMeter::Of().Cause = Was;
	FAshenMeter::Of().CauseHue = WasHue;
}
