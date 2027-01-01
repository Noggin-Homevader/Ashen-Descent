#include "AshenTotem.h"
#include "EngineUtils.h"

#include "AshenCombat.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

AAshenTotem::AAshenTotem()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));
	Pole->SetupAttachment(RootComponent);
	Pole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pole->SetCanEverAffectNavigation(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 190.f));
	Light->IntensityUnits = ELightUnits::Candelas;
	Light->AttenuationRadius = 700.f;
	Light->CastShadows = false;
}

const TCHAR* AAshenTotem::ModelFor(const FString& Skill)
{
	static const TMap<FString, const TCHAR*> All = { { TEXT("Storm Totem"), TEXT("totem_storm") }, { TEXT("Static Totem"), TEXT("totem_static") }, { TEXT("Lightning Rod"), TEXT("totem_rod") }, { TEXT("Spirit Link Totem"), TEXT("totem_link") },
		{ TEXT("Stone Totem"), TEXT("totem_stone") }, { TEXT("Battle Totem"), TEXT("totem_battle") }, { TEXT("Rallying Totem"), TEXT("totem_rally") } };
	const TCHAR* const* Found = All.Find(Skill);
	return Found ? *Found : nullptr;
}

// The nearest spot to the one wanted that no other totem is standing in.
static FVector Clear(UWorld* World, const FVector& Wanted, const FVector& Way)
{
	constexpr float Room = 190.f;
	const FVector Side = FVector(-Way.Y, Way.X, 0.f).GetSafeNormal();
	for (int32 Try = 0; World && Try < 9; ++Try)
	{
		const float Off = ((Try + 1) / 2) * (Try % 2 ? Room : -Room);
		const FVector Spot = Wanted + Side * Off;
		bool bFree = true;
		for (TActorIterator<AAshenTotem> It(World); It && bFree; ++It)
		{
			bFree = FVector::DistSquared2D(It->GetActorLocation(), Spot) > FMath::Square(Room * 0.9f);
		}
		FHitResult Wall;
		if (bFree && (Try == 0 || !World->LineTraceSingleByChannel(Wall, Wanted + FVector(0.f, 0.f, 90.f), Spot + FVector(0.f, 0.f, 90.f), ECC_WorldStatic)))
		{
			return Spot;
		}
	}
	return Wanted;
}

AAshenTotem* AAshenTotem::Plant(UWorld* World, const FVector& Wanted, const FString& Skill, const FAshenLook& InLook, float InRadius, float Seconds)
{
	const FVector InGround = Clear(World, Wanted, InLook.Way.Vector());
	const TCHAR* Name = ModelFor(Skill);
	UStaticMesh* Mesh = Name ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	AAshenTotem* Made = Mesh && World ? World->SpawnActor<AAshenTotem>(InGround, FRotator(0.f, InLook.Way.Yaw + 180.f, 0.f)) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	Made->Look = InLook;
	Made->Ground = InGround;
	Made->Radius = InRadius;
	Made->Lasts = Seconds;
	Made->bCrackles = InLook.Element == TEXT("Lightning");
	Made->Pole->SetStaticMesh(Mesh);
	Made->Paint = Made->Pole->CreateDynamicMaterialInstance(0);
	const FLinearColor Lit = InLook.Main / FMath::Max(InLook.Main.GetMax(), 0.05f);
	if (Made->Paint)
	{
		Made->Paint->SetVectorParameterValue(TEXT("Rune"), Lit);
		Made->Paint->SetVectorParameterValue(TEXT("Gem"), Lit);
	}
	Made->Light->SetLightColor(Lit);
	Made->Pole->SetRelativeLocation(FVector(0.f, 0.f, -260.f));
	AAshenSparks::Play(World, InGround + FVector(0.f, 0.f, 20.f), EAshenSpell::HitSpark, 170.f, 0.f, nullptr, &Made->Look);
	return Made;
}

void AAshenTotem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > Lasts + 0.6f)
	{
		Destroy();
		return;
	}
	// Driven up out of the ground with a jolt, and drawn back into it at the end.
	const float In = FMath::Clamp(Age / 0.28f, 0.f, 1.f), Out = FMath::Clamp((Age - Lasts) / 0.55f, 0.f, 1.f);
	const float Up = 1.f - FMath::Pow(1.f - In, 3.f) * FMath::Cos(In * 7.f), Since = FMath::Max(0.f, 1.3f - UntilBeat);
	const float Beat = Age > 0.35f && Out <= 0.f ? FMath::Exp(-Since * 5.f) : 0.f;
	Pole->SetRelativeLocation(FVector(0.f, 0.f, -260.f * (1.f - Up) - 260.f * Out * Out));
	Pole->SetRelativeScale3D(FVector(1.f + 0.035f * Beat, 1.f + 0.035f * Beat, 1.f - 0.02f * Beat));
	Light->SetIntensity((6.f + 34.f * Beat) * Up * (1.f - Out));
	if (Paint)
	{
		Paint->SetScalarParameterValue(TEXT("Power"), 4.f + 16.f * Beat);
		Paint->SetScalarParameterValue(TEXT("GemPower"), 1.8f + 5.f * Beat);
	}
	if (Out > 0.f)
	{
		return;
	}
	UntilBeat -= DeltaSeconds;
	if (UntilBeat <= 0.f)
	{
		UntilBeat = 1.3f;
		FAshenLook Pulse = Look;
		Pulse.Skill = NAME_None;
		AAshenSparks::Play(GetWorld(), Ground + FVector(0.f, 0.f, 62.f), EAshenSpell::Pulse, Radius, 0.f, nullptr, &Pulse);
	}
	UntilArc -= DeltaSeconds;
	if (bCrackles && UntilArc <= 0.f)
	{
		// It throws a spark at a foe, or at the bare ground.
		UntilArc = FMath::FRandRange(0.25f, 0.5f);
		const TArray<ACharacter*> Foes = AshenCombat::EnemiesNear(UGameplayStatics::GetPlayerPawn(this, 0), Ground + FVector(0.f, 0.f, 90.f), Radius);
		const FVector To = Foes.Num() ? Foes[FMath::RandHelper(Foes.Num())]->GetActorLocation() : Ground + FRotator(0.f, FMath::FRand() * 360.f, 0.f).Vector() * Radius * FMath::FRandRange(0.4f, 0.95f);
		FAshenLook Spark = Look;
		Spark.Skill = NAME_None;
		AAshenSparks::Line(GetWorld(), Ground + FVector(0.f, 0.f, 205.f), To, Spark);
	}
}
