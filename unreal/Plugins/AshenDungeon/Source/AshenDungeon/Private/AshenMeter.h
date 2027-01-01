#pragma once

#include "CoreMinimal.h"

/** What the hero deals and takes, for the damage panel and the numbers that rise off a blow. */
struct FAshenMeter
{
	struct FFloat
	{
		FVector At;
		FString Text;
		FLinearColor Hue;
		float Size = 13.f;
		double Born = 0.0;
		/** Which way it drifts, so that a flurry can be read. */
		float Aside = 0.f;
	};
	struct FSource
	{
		FString Name;
		FLinearColor Hue;
		float Total = 0.f;
	};

	static FAshenMeter& Of();

	/** Starts again, as for a new place. */
	void Clear();
	/** Something was struck. What by comes from the FAshenCause standing at the time. */
	void Hit(const FVector& At, float Amount, double Now);
	void Hurt(const FVector& At, float Amount, double Now);
	void Mend(const FVector& At, float Amount, double Now);
	void Word(const FVector& At, const FString& Text, const FLinearColor& Hue, double Now, float Size = 11.f);
	void Tick(double Now, float DeltaTime);

	/** The last few seconds, the whole fight, and the best second of it. */
	float Live = 0.f, Average = 0.f, Peak = 0.f, Total = 0.f, Lasted = 0.f, Best = 0.f;
	/** The hardest worker first. */
	TArray<FSource> Sources;
	TArray<FFloat> Floats;

	/** The next blow is a telling one. */
	bool bCrit = false;
	FString Cause;
	FLinearColor CauseHue = FLinearColor(1.f, 0.93f, 0.8f);
	/** The skill that gave each blessing, for its picture, and how long it was given for. */
	TMap<FName, FName> Gave;
	TMap<FName, float> Given;

	static FString Count(float Amount);
	/** The fight is reckoned in eighths of what Ashen Descent reckons in; health and harm are told in its own numbers. */
	static constexpr float Told = 8.f;

private:
	TArray<FVector2d> Recent;
	double Began = 0.0, Last = -100.0, MendAt = 0.0;
	float Mended = 0.f;
	int32 Turn = 0;
};

/** Names what strikes while it stands. */
struct FAshenCause
{
	FAshenCause(const FString& Name, const FName& Element = NAME_None);
	~FAshenCause();

private:
	FString Was;
	FLinearColor WasHue;
};
