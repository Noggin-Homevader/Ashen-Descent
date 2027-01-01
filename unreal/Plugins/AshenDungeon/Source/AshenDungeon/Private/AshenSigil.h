#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenSigil.generated.h"

class ACharacter;
class UInstancedStaticMeshComponent;

/**
 * The Ashen Runes in the world, drawn in light as Ashen Descent draws them: the circle under whoever casts, which has a
 * design for each kind of spell; the hunter's rune that marks whatever stands in it; and the runes over a blessed hero.
 */
UCLASS()
class AAshenSigil : public AActor
{
	GENERATED_BODY()

public:
	AAshenSigil();

	/** Traces the circle for a spell under someone, and goes with them. Tier from 0 to 2 makes it wider. */
	static AAshenSigil* Cast(AActor* Under, const FString& Kind, FName Element, const FString& Skill, int32 Tier, float Seconds, const FRotator& Way, const TArray<FName>& Raises = TArray<FName>());
	/** Writes the hunter's rune on the ground for a while. */
	static AAshenSigil* Mark(UWorld* World, const FVector& Ground, float Radius, float Seconds, bool bWeakens, float Worse);
	/** Keeps the runes of whatever is raised hanging over a hero. */
	static AAshenSigil* Crown(ACharacter* Over);
	/** Which blessings are on, by Ashen Descent's short names. */
	TArray<FName> Blessings;

	virtual void Tick(float DeltaSeconds) override;

	/** Tapers and turns, in Ashen Descent's units, for others that draw with light. */
	static int32 RuneOf(FName Element);

private:
	enum class EUse : uint8 { Cast, Mark, Crown };
	void Line(double X0, double Y0, double X1, double Y1, float Wide, const FLinearColor& Colour, float Light);
	void Poly(double X, double Y, double R, int32 Sides, double Turn, float Wide, const FLinearColor& Colour, float Light);
	void Rune(double X, double Y, double Size, int32 Which, double Turn, const FLinearColor& Colour, float Light);
	void Stroke(const FVector& A, const FVector& B, const FVector& Up, float Wide, const FLinearColor& Colour, float Light);
	void DrawCast(double Time);
	void DrawMark(double Time);
	void DrawCrown(double Time);
	void Show();

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Strokes;
	TArray<FTransform> Laid;
	TArray<float> Painted;
	TWeakObjectPtr<AActor> Under;
	EUse Use = EUse::Cast;
	FString Figure;
	FName Element;
	TArray<FName> Raises;
	int32 Hash = 0;
	float Wider = 1.f, Age = 0.f, Lasts = 1.f, Yaw = 0.f, Radius = 300.f, Eye = 0.f, Worse = 0.3f;
	bool bWeakens = false;
	/** The size of one of Ashen Descent's units here, in centimetres. */
	double Unit = 3.5;
};
