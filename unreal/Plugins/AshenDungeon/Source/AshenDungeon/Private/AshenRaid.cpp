#include "AshenRaid.h"
#include "AshenThreat.h"
#include "AshenUiOptions.h"
#include "AshenChart.h"
#include "AshenField.h"

#include "AIController.h"
#include "AshenCombat.h"
#include "AshenData.h"
#include "AshenGrade.h"
#include "AshenWild.h"
#include "AshenKitComponent.h"
#include "AshenMonster.h"
#include "AshenRaidBody.h"
#include "AshenSave.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "BrainComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Volume.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

float FAshenRaidField::X = 960.f;
float FAshenRaidField::Y = 850.f;

namespace
{
	/** Centimetres to one of Ashen Descent's units: chosen so that running clear takes as long as it does there. */
	constexpr float Px = 3.4f;
	constexpr float Bulk = 150.f;
	float& FieldX = FAshenRaidField::X;
	float& FieldY = FAshenRaidField::Y;
	/** A chart's cells across, and each cell's size in units. */

	FLinearColor Hex(const TCHAR* Code)
	{
		return FLinearColor(FColor::FromHex(Code));
	}

	/** The land and sky of each raid. */
	struct FLand
	{
		const TCHAR* Key;
		const TCHAR* Top;
		const TCHAR* Mid;
		const TCHAR* Low;
		const TCHAR* SunColour;
		float SunYaw, SunPitch, SunPower, AirPower;
		const TCHAR* Fog;
		float FogThick;
		FLinearColor A, B, C;
		/** How high the land about it stands, and how it lies: 0 moor, 1 dunes, 2 mountains, 3 mire. */
		float High;
		int32 Lie;
		const TCHAR* Mote;
		float Cloud, Eclipse;
	};
	const FLand Lands[] = {
		{ TEXT("skarn"), TEXT("2A3442"), TEXT("5A5A62"), TEXT("C08A5A"), TEXT("FFD090"), 40.f, -17.f, 7.f, 3.2f, TEXT("6E6A68"), 0.010f, FLinearColor(0.022f, 0.04f, 0.012f), FLinearColor(0.055f, 0.075f, 0.022f), FLinearColor(0.075f, 0.07f, 0.06f), 1500.f, 0, TEXT("D8C8A0"), 0.9f, 0.f },
		{ TEXT("ash"), TEXT("130F1E"), TEXT("5A3038"), TEXT("8A3C2C"), TEXT("FFB890"), 12.f, -24.f, 5.5f, 3.f, TEXT("6A3A38"), 0.009f, FLinearColor(0.2f, 0.1f, 0.06f), FLinearColor(0.34f, 0.2f, 0.11f), FLinearColor(0.12f, 0.07f, 0.055f), 1300.f, 1, TEXT("FFB070"), 0.3f, 1.f },
		{ TEXT("vhool"), TEXT("10181C"), TEXT("222E2C"), TEXT("3A4E46"), TEXT("D8F0D0"), 30.f, -38.f, 3.6f, 4.4f, TEXT("233A30"), 0.02f, FLinearColor(0.028f, 0.03f, 0.018f), FLinearColor(0.06f, 0.062f, 0.034f), FLinearColor(0.03f, 0.024f, 0.014f), 420.f, 3, TEXT("B8FF90"), 0.92f, 0.f },
		{ TEXT("hrim"), TEXT("18222F"), TEXT("4A5A70"), TEXT("8498B0"), TEXT("E8F0FF"), 65.f, -30.f, 4.6f, 3.6f, TEXT("4A6488"), 0.014f, FLinearColor(0.42f, 0.5f, 0.62f), FLinearColor(0.66f, 0.74f, 0.85f), FLinearColor(0.2f, 0.3f, 0.42f), 3600.f, 2, TEXT("F4FAFF"), 0.85f, 0.f } };

	const FLand& LandOf(const TCHAR* Key)
	{
		for (const FLand& Each : Lands)
		{
			if (FCString::Strcmp(Each.Key, Key) == 0)
			{
				return Each;
			}
		}
		return Lands[0];
	}

	UStaticMesh* Model(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Monsters/%s/%s/StaticMeshes/%s.%s"), Name, Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	double Noise(double X, double Y)
	{
		return FMath::PerlinNoise2D(FVector2D(X, Y)) * 0.6 + FMath::PerlinNoise2D(FVector2D(X * 2.3 + 7.1, Y * 2.3 + 3.7)) * 0.28 + FMath::PerlinNoise2D(FVector2D(X * 5.1 + 1.3, Y * 5.1)) * 0.12;
	}

	double Rise(double A, double B, double X)
	{
		X = FMath::Clamp((X - A) / (B - A), 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}

	/** Seconds that must pass before each answered move comes again. */
	float Between(FName Move)
	{
		static const TMap<FName, float> Rest = { { TEXT("doom"), 55.f }, { TEXT("menhirs"), 34.f }, { TEXT("tower"), 42.f }, { TEXT("watch"), 60.f }, { TEXT("lastlight"), 36.f }, { TEXT("burrow"), 40.f }, { TEXT("brood"), 58.f },
			{ TEXT("frostbreath"), 34.f }, { TEXT("icefall"), 30.f }, { TEXT("buffet"), 40.f }, { TEXT("deepfreeze"), 36.f }, { TEXT("blacktide"), 34.f }, { TEXT("lure"), 38.f }, { TEXT("clutch"), 52.f }, { TEXT("tongue"), 30.f },
			{ TEXT("beam"), 34.f }, { TEXT("crawl"), 28.f }, { TEXT("lanes"), 24.f }, { TEXT("seeds"), 36.f }, { TEXT("doors"), 40.f }, { TEXT("kings"), 70.f }, { TEXT("mirror"), 26.f }, { TEXT("flight"), 38.f }, { TEXT("snapbreath"), 17.f }, { TEXT("skybreath"), 40.f } };
		return Rest.FindRef(Move);
	}

	struct FMoveWords { const TCHAR* Move; const TCHAR* Name; const TCHAR* Tip; bool bAnswer; };
	const FMoveWords* WordsOf(FName Move)
	{
		static const FMoveWords All[] = {
			{ TEXT("cleave"), TEXT("Rending Sweep"), TEXT("Get behind it"), false }, { TEXT("slams"), TEXT("Sundering Steps"), TEXT("Keep moving"), false }, { TEXT("rings"), TEXT("In, Then Out"), TEXT("Stand close, then get away"), false },
			{ TEXT("doom"), TEXT("Chant of Ruin"), TEXT("Strike hard and break the chant!"), true }, { TEXT("menhirs"), TEXT("Standing Stones"), TEXT("Hide behind a stone!"), true }, { TEXT("tower"), TEXT("The Tower Falls"), TEXT("Stand in the ring!"), true },
			{ TEXT("watch"), TEXT("Lamps of the Watch"), TEXT("Kill the watch before the lamp is lit"), false }, { TEXT("landslide"), TEXT("Landslide"), TEXT("Find the gap"), false }, { TEXT("lastlight"), TEXT("The Last Light"), TEXT("Stand in the last light!"), true },
			{ TEXT("burrow"), TEXT("It Goes Under"), TEXT("It hunts footsteps: leave the marked ground!"), true }, { TEXT("brood"), TEXT("Its Young"), TEXT("Kill the brood before it feeds"), false }, { TEXT("glass"), TEXT("Sea of Glass"), TEXT("Step onto the stripe that just burned"), false },
			{ TEXT("sinking"), TEXT("Sinking Sands"), TEXT("Run against the sand, then get clear"), false }, { TEXT("frostbreath"), TEXT("Frost Breath"), TEXT("Get round behind the sweep"), true }, { TEXT("icefall"), TEXT("The Sky Breaks"), TEXT("Keep moving"), true },
			{ TEXT("buffet"), TEXT("Wing Buffet"), TEXT("Fight your way in"), true }, { TEXT("deepfreeze"), TEXT("Deep Freeze"), TEXT("Put a spire between you and her!"), true }, { TEXT("blacktide"), TEXT("The Black Tide"), TEXT("Find the dry gap"), true },
			{ TEXT("lure"), TEXT("Come to the Light"), TEXT("Fight the pull, then get clear"), true }, { TEXT("clutch"), TEXT("The Clutch Hatches"), TEXT("Break them before she takes them back"), false }, { TEXT("tongue"), TEXT("Her Tongue"), TEXT("Keep moving"), true },
			{ TEXT("beam"), TEXT("The Turning Light"), TEXT("Run ahead of the beams"), true }, { TEXT("crawl"), TEXT("It Follows You"), TEXT("Keep running: the ground behind you goes"), false }, { TEXT("lanes"), TEXT("Lines in the Ground"), TEXT("Step between the lines"), false },
			{ TEXT("seeds"), TEXT("Seeds of Ruin"), TEXT("Tread on every seed before they open!"), true }, { TEXT("doors"), TEXT("Nowhere Is Safe"), TEXT("Only the pale ground is spared!"), true }, { TEXT("kings"), TEXT("The Old Guard"), TEXT("Kill the guard: nothing harms it while they stand"), false },
			{ TEXT("mirror"), TEXT("Three as One"), TEXT("Find the ground all three have missed"), false }, { TEXT("flight"), TEXT("On the Wing"), TEXT("Get off the line it has marked!"), true },
			{ TEXT("snapbreath"), TEXT("Over Her Shoulder"), TEXT("Her head follows you: cross it!"), true }, { TEXT("skybreath"), TEXT("Winter from Above"), TEXT("Off the line, and off the ice!"), true } };
		for (const FMoveWords& Each : All)
		{
			if (Move == Each.Move)
			{
				return &Each;
			}
		}
		return nullptr;
	}
}

AAshenRaid::AAshenRaid()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AAshenRaid* AAshenRaid::In(const UObject* World)
{
	return Cast<AAshenRaid>(UGameplayStatics::GetActorOfClass(World, StaticClass()));
}

FVector AAshenRaid::World(const FVector2D& Place, float High) const
{
	return Middle + FVector(Place.X * Px, Place.Y * Px, High);
}

FVector2D AAshenRaid::Local(const FVector& Place) const
{
	return FVector2D((Place.X - Middle.X) / Px, (Place.Y - Middle.Y) / Px);
}

FVector2D AAshenRaid::HeroAt() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero ? Local(Hero->GetActorLocation()) : FVector2D(0.0, FieldY);
}

FVector2D AAshenRaid::HeroGoing() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero ? FVector2D(Hero->GetVelocity()) / Px : FVector2D::ZeroVector;
}

FVector2D AAshenRaid::Within(FVector2D Place, float Margin)
{
	Place.X = FMath::Clamp(Place.X, -FieldX + Margin, FieldX - Margin);
	Place.Y = FMath::Clamp(Place.Y, -FieldY + Margin, FieldY - Margin);
	// The field is round-cornered: nothing asked for may lie past its rim.
	const double Out = FMath::Sqrt(FMath::Square(Place.X / FieldX) + FMath::Square(Place.Y / FieldY)), Most = 0.95 - Margin / FieldX * 0.5;
	return Out > Most ? Place * (Most / Out) : Place;
}

void AAshenRaid::Tell(const FString& Message, float Seconds) const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (const UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->Tell(Message, Seconds);
	}
}

// ---- the field

void AAshenRaid::Begin(FName Raid, int32 InTier, int32 Floor, TSubclassOf<ACharacter> Monsters, TSubclassOf<ACharacter> BossBody)
{
	Def = FAshenRaidDef::Of(Raid);
	Def = Def ? Def : &FAshenRaidDef::All()[0];
	bScouting = InTier <= 0;
	// Room to fly in, for the one with wings.
	const bool bWinged = Def->Key == FString(TEXT("hrim"));
	FieldX = bWinged ? 1300.f : 960.f;
	FieldY = bWinged ? 1150.f : 850.f;
	Tier = FMath::Clamp(InTier, 0, 3);
	Face = &FAshenRaidTier::Of(Def->Key, FMath::Max(Tier, 1));
	FloorNumber = FMath::Max(Floor, Def->Home);
	MonsterClass = Monsters;
	BossClass = BossBody;
	// In the middle of the ground that can be walked on.
	Middle = FVector::ZeroVector;
	for (TActorIterator<AVolume> Each(GetWorld()); Each; ++Each)
	{
		if (!Each->GetClass()->GetName().StartsWith(TEXT("NavMeshBounds")))
		{
			continue;
		}
		const FBox Bounds = Each->GetComponentsBoundingBox(true);
		Middle = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, 0.0);
	}
	SetActorLocation(Middle);
	BuildGround();
	BuildSky();
	BuildArena();

	auto Marks = [this](const FLinearColor& Colour, float High) -> UAshenField*
	{
		UAshenField* Made = NewObject<UAshenField>(this);
		Made->SetupAttachment(RootComponent);
		Made->RegisterComponent();
		Made->Begin(Middle + FVector(0.0, 0.0, High), FieldX * 2.12f * Px, 200, Colour, 22.f);
		return Made;
	};
	Danger = Marks(FLinearColor(1.f, 0.09f, 0.03f), 4.f);
	Haven = Marks(Hue().Element == TEXT("Ice") ? FLinearColor(0.3f, 0.75f, 1.f) : FLinearColor(1.f, 0.72f, 0.22f), 7.f);
	RaiseBoss();
}

float AAshenRaid::GroundAt(double X, double Y) const
{
	const FLand& Land = LandOf(Def->Key);
	const double Out = FMath::Sqrt(FMath::Square(X / (FieldX * Px)) + FMath::Square(Y / (FieldY * Px)));
	const double Lift = Rise(1.12, 2.1, Out), Far = Rise(1.3, 5.5, Out);
	if (Lift <= 0.0)
	{
		return 0.f;
	}
	switch (Land.Lie)
	{
	case 1:
	{
		// Dunes: long ridges, steep on one side.
		const double Wave = FMath::Frac(X / 3100.0 + 0.35 * FMath::PerlinNoise2D(FVector2D(X / 4200.0, Y / 2900.0)) + Y / 9000.0);
		const double Ridge = Wave < 0.72 ? Rise(0.0, 0.72, Wave) : 1.0 - Rise(0.72, 1.0, Wave);
		return Lift * (Ridge * Land.High * (0.35 + 0.65 * Far) + 120.0 * Noise(X / 900.0, Y / 900.0));
	}
	case 2:
	{
		const double Peak = 1.0 - FMath::Abs(FMath::PerlinNoise2D(FVector2D(X / 7600.0 + 3.1, Y / 7600.0)));
		return Lift * (Peak * Peak * Land.High * (0.12 + 1.5 * Far) + 260.0 * Noise(X / 1500.0, Y / 1500.0));
	}
	case 3:
		return Lift * (-150.0 + Land.High * Noise(X / 1700.0, Y / 1700.0) + 900.0 * Rise(4.0, 6.5, Out));
	default:
		return Lift * (Land.High * (0.3 + 0.9 * Far) * (0.45 + 0.9 * Noise(X / 5200.0, Y / 5200.0)) + 90.0 * Noise(X / 800.0, Y / 800.0));
	}
}

void AAshenRaid::BuildGround()
{
	const FLand& Land = LandOf(Def->Key);
	UProceduralMeshComponent* Ground = NewObject<UProceduralMeshComponent>(this);
	Ground->SetupAttachment(RootComponent);
	Ground->bUseAsyncCooking = true;
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ground->SetCanEverAffectNavigation(false);
	Ground->RegisterComponent();
	// Finer near the field, coarser far off.
	constexpr int32 Half = 100;
	auto Step = [](int32 I) { const double T = static_cast<double>(I) / Half; return FMath::Sign(T) * (FMath::Abs(T) * 9000.0 + FMath::Pow(FMath::Abs(T), 3.0) * 26000.0); };
	TArray<FVector> Points, Normals;
	TArray<FVector2D> Spread;
	TArray<int32> Faces;
	TArray<FLinearColor> NoColours;
	TArray<FProcMeshTangent> NoTangents;
	constexpr int32 Row = Half * 2 + 1;
	Points.Reserve(Row * Row);
	for (int32 J = -Half; J <= Half; ++J)
	{
		for (int32 I = -Half; I <= Half; ++I)
		{
			const double X = Step(I), Y = Step(J), Near = 60.0;
			Points.Add(FVector(X, Y, GroundAt(X, Y)));
			Normals.Add(FVector(GroundAt(X - Near, Y) - GroundAt(X + Near, Y), GroundAt(X, Y - Near) - GroundAt(X, Y + Near), 2.0 * Near).GetSafeNormal());
			Spread.Add(FVector2D(X, Y) / 400.0);
		}
	}
	for (int32 J = 0; J < Row - 1; ++J)
	{
		for (int32 I = 0; I < Row - 1; ++I)
		{
			const int32 A = J * Row + I;
			Faces.Append({ A, A + Row, A + 1, A + 1, A + Row, A + Row + 1 });
		}
	}
	Ground->CreateMeshSection_LinearColor(0, Points, Faces, Normals, Spread, NoColours, NoTangents, false);
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_RaidGround.M_RaidGround")))
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Paint, Ground);
		Own->SetVectorParameterValue(TEXT("ColA"), Land.A);
		Own->SetVectorParameterValue(TEXT("ColB"), Land.B);
		Own->SetVectorParameterValue(TEXT("ColC"), Land.C);
		Own->SetScalarParameterValue(TEXT("Ripple"), Land.Lie == 1 ? 1.f : 0.f);
		Own->SetScalarParameterValue(TEXT("Wet"), Land.Lie == 3 ? 1.f : 0.f);
		Own->SetScalarParameterValue(TEXT("Snow"), Land.Lie == 2 ? 1.f : 0.f);
		Ground->SetMaterial(0, Own);
	}
	// What is walked on is flat and unseen.
	UBoxComponent* Floor = NewObject<UBoxComponent>(this);
	Floor->SetupAttachment(RootComponent);
	Floor->SetBoxExtent(FVector(FieldX * Px * 1.5f, FieldY * Px * 1.5f, 50.f));
	Floor->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->SetMobility(EComponentMobility::Movable);
	Floor->SetCanEverAffectNavigation(true);
	Floor->RegisterComponent();
	Floor->SetRelativeLocation(FVector(0.f, 0.f, -50.f));
	if (Land.Lie == 3)
	{
		UStaticMeshComponent* Water = NewObject<UStaticMeshComponent>(this);
		Water->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Water->SetupAttachment(RootComponent);
		Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Water->SetCastShadow(false);
		Water->RegisterComponent();
		Water->SetRelativeLocation(FVector(0.f, 0.f, -46.f));
		Water->SetRelativeScale3D(FVector(700.f, 700.f, 1.f));
		if (UMaterialInterface* Liquid = AshenWild::Water(this, AshenWild::EWater::Mire))
		{
			Water->SetMaterial(0, Liquid);
		}
	}
}

void AAshenRaid::BuildSky()
{
	const FLand& Land = LandOf(Def->Key);
	for (TActorIterator<ASkyLight> Other(GetWorld()); Other; ++Other)
	{
		Other->GetLightComponent()->SetVisibility(false);
	}
	const FRotator Way(Land.SunPitch, Land.SunYaw + 180.f, 0.f);
	UStaticMeshComponent* Sky = NewObject<UStaticMeshComponent>(this);
	Sky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Sky->SetupAttachment(RootComponent);
	Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sky->SetCastShadow(false);
	Sky->bAffectDynamicIndirectLighting = false;
	Sky->bAffectDistanceFieldLighting = false;
	Sky->RegisterComponent();
	Sky->SetRelativeScale3D(FVector(2400.f));
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_RaidSky.M_RaidSky")))
	{
		SkyPaint = UMaterialInstanceDynamic::Create(Paint, Sky);
		SkyPaint->SetVectorParameterValue(TEXT("Top"), Hex(Land.Top));
		SkyPaint->SetVectorParameterValue(TEXT("Mid"), Hex(Land.Mid));
		SkyPaint->SetVectorParameterValue(TEXT("Low"), Hex(Land.Low));
		SkyPaint->SetVectorParameterValue(TEXT("SunColour"), Hex(Land.SunColour));
		SkyPaint->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(-Way.Vector()));
		SkyPaint->SetScalarParameterValue(TEXT("Cloud"), Land.Cloud);
		SkyPaint->SetScalarParameterValue(TEXT("Eclipse"), Land.Eclipse);
		Sky->SetMaterial(0, SkyPaint);
	}
	Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->Intensity = Land.SunPower;
	Sun->LightColor = FColor::FromHex(Land.SunColour);
	Sun->DynamicShadowDistanceMovableLight = 14000.f;
	Sun->RegisterComponent();
	Sun->SetWorldRotation(Way);
	Air = NewObject<USkyLightComponent>(this);
	Air->SetupAttachment(RootComponent);
	Air->SetMobility(EComponentMobility::Movable);
	Air->bRealTimeCapture = true;
	Air->Intensity = Land.AirPower;
	Air->RegisterComponent();
	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(this);
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = Land.FogThick;
	Haze->FogHeightFalloff = 0.05f;
	Haze->StartDistance = 2600.f;
	Haze->FogMaxOpacity = 0.92f;
	Haze->RegisterComponent();
	Haze->SetFogInscatteringColor(Hex(Land.Fog) * 0.7f);
	AshenGrade::Add(this, AshenGrade::EMood::Dusk);
	// The light the thing carries: the watch lamp, the swallowed sun, the lure, the cold.
	Heart = NewObject<UPointLightComponent>(this);
	Heart->SetupAttachment(RootComponent);
	Heart->SetMobility(EComponentMobility::Movable);
	Heart->IntensityUnits = ELightUnits::Candelas;
	Heart->Intensity = 260.f;
	Heart->AttenuationRadius = 4000.f;
	Heart->LightColor = FMath::Lerp(Hex(Face->Colour), FLinearColor(1.f, 0.95f, 0.88f), 0.45f).ToFColor(true);
	Heart->SourceRadius = 60.f;
	Heart->CastShadows = false;
	Heart->RegisterComponent();
	// A soft light from where the hero is, on the beast and nothing else, so that its shape is never lost against the sky.
	Fill = NewObject<UPointLightComponent>(this);
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->IntensityUnits = ELightUnits::Candelas;
	Fill->Intensity = 420.f;
	Fill->AttenuationRadius = 6600.f;
	Fill->LightColor = FMath::Lerp(Hex(Face->Colour), FLinearColor(1.f, 0.96f, 0.9f), 0.72f).ToFColor(true);
	Fill->SourceRadius = 220.f;
	Fill->CastShadows = false;
	Fill->LightingChannels.bChannel0 = false;
	Fill->LightingChannels.bChannel1 = true;
	Fill->RegisterComponent();
}

UStaticMeshComponent* AAshenRaid::Put(const TCHAR* Name, const FVector2D& Place, float Size, float Yaw, float Tilt, float High)
{
	UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(this);
	Made->SetStaticMesh(Model(Name));
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetupAttachment(RootComponent);
	Made->RegisterComponent();
	const double X = Place.X * Px, Y = Place.Y * Px;
	Made->SetRelativeLocationAndRotation(FVector(X, Y, GroundAt(X, Y) + High), FRotator(0.f, FMath::RadiansToDegrees(Yaw), 0.f).Quaternion() * FRotator(FMath::RadiansToDegrees(Tilt), 0.f, 0.f).Quaternion());
	// The files stand 1.69 metres to a unit.
	Made->SetRelativeScale3D(FVector(Size * Px / 168.85f));
	return Made;
}

void AAshenRaid::BuildArena()
{
	const FName Key(Def->Key);
	auto Rim = [](double Angle, double Out) { return FVector2D(FMath::Cos(Angle) * FieldX * Out, FMath::Sin(Angle) * FieldY * Out); };
	struct FFar { double Angle, Out; float Size, Yaw, Tilt; };
	if (Key == TEXT("skarn"))
	{
		// The ring of stones the giant was born in, and what is left of its towers.
		for (int32 I = 0; I < 18; ++I)
		{
			if (I % 9 != 4)
			{
				Put(TEXT("rwstone"), Rim(I / 18.0 * UE_DOUBLE_TWO_PI + .1 * FMath::Sin(I * 7.3), 1.04 + .05 * FMath::Sin(I * 3.1)), 230 + 110 * FMath::Abs(FMath::Sin(I * 2.7f)), I * 2.4f, .13f * FMath::Sin(I * 5.1f), -14.f);
			}
		}
		for (const FFar& Each : { FFar{ .75, 1.5, 640, 1.9f, .03f }, FFar{ 2.5, 1.62, 470, 4.2f, -.05f }, FFar{ 4.1, 1.55, 760, .4f, .02f }, FFar{ 5.4, 1.7, 560, 2.6f, .06f } })
		{
			Put(TEXT("rwruin"), Rim(Each.Angle, Each.Out), Each.Size, Each.Yaw, Each.Tilt, -20.f);
		}
	}
	else if (Key == TEXT("ash"))
	{
		for (int32 I = 0; I < 20; ++I)
		{
			if (I % 10 != 5)
			{
				const bool bFallen = I % 7 == 3;
				Put(TEXT("r2pillar"), Rim(I / 20.0 * UE_DOUBLE_TWO_PI + .06 * FMath::Sin(I * 5.3), 1.06 + .04 * FMath::Sin(I * 3.7)), 230 + 150 * FMath::Abs(FMath::Sin(I * 2.3f)), I * 1.9f, bFallen ? 1.45f : .10f * FMath::Sin(I * 4.1f), bFallen ? 85.f : -85.f);
			}
		}
		// The sun from over the door, half buried.
		for (const FFar& Each : { FFar{ 4.71, 1.55, 1500, 0.f, .16f }, FFar{ .9, 1.5, 620, 2.2f, -.5f }, FFar{ 2.6, 1.46, 460, .8f, .7f } })
		{
			Put(TEXT("r2disc"), Rim(Each.Angle, Each.Out), Each.Size, Each.Yaw, Each.Tilt, Each.Size * .13f * Px);
		}
		for (const FFar& Each : { FFar{ .4, 1.5, 560, 1.1f, .05f }, FFar{ 1.9, 1.55, 680, .4f, -.04f }, FFar{ 3.4, 1.5, 520, 2.8f, .12f }, FFar{ 5.4, 1.6, 720, 1.9f, .03f }, FFar{ 5.9, 1.45, 430, .2f, -.2f } })
		{
			Put(TEXT("r2pillar"), Rim(Each.Angle, Each.Out), Each.Size, Each.Yaw, Each.Tilt, -68.f);
		}
	}
	else if (Key == TEXT("vhool"))
	{
		// Clutches, and the ribs of old meals, round the water's edge.
		for (int32 I = 0; I < 22; ++I)
		{
			const double Angle = I / 22.0 * UE_DOUBLE_TWO_PI + .09 * FMath::Sin(I * 5.3), Out = 1.04 + .06 * FMath::Sin(I * 3.7);
			if (I % 3 == 0)
			{
				Put(TEXT("r3rib"), Rim(Angle, Out), 170 + 110 * FMath::Abs(FMath::Sin(I * 2.3f)), Angle + 1.5708f, .12f * FMath::Sin(I * 4.1f), -20.f);
			}
			else
			{
				Put(TEXT("r3egg"), Rim(Angle, Out), 90 + 70 * FMath::Abs(FMath::Sin(I * 1.9f)), I * 2.2f, 0.f, -10.f);
			}
		}
		for (const FFar& Each : { FFar{ .9, 1.5, 520, .6f, .08f }, FFar{ 2.7, 1.55, 430, 2.2f, -.1f }, FFar{ 4.4, 1.5, 600, 4.1f, .05f }, FFar{ 5.8, 1.6, 380, 5.3f, -.04f } })
		{
			Put(TEXT("r3rib"), Rim(Each.Angle, Each.Out), Each.Size, Each.Yaw, Each.Tilt, -60.f);
		}
	}
	else
	{
		for (int32 I = 0; I < 20; ++I)
		{
			if (I % 7 != 3)
			{
				Put(TEXT("r4ice"), Rim(I / 20.0 * UE_DOUBLE_TWO_PI + .11 * FMath::Sin(I * 5.3), 1.06 + .07 * FMath::Sin(I * 3.7)), 130 + 150 * FMath::Abs(FMath::Sin(I * 2.3f)), I * 2.2f, .14f * FMath::Sin(I * 4.1f), -34.f);
			}
		}
		for (const FFar& Each : { FFar{ .9, 1.55, 520, .6f, .10f }, FFar{ 2.7, 1.6, 400, 2.2f, -.12f }, FFar{ 4.4, 1.55, 610, 4.1f, .07f }, FFar{ 5.8, 1.65, 360, 5.3f, -.05f } })
		{
			Put(TEXT("r4ice"), Rim(Each.Angle, Each.Out), Each.Size, Each.Yaw, Each.Tilt, -100.f);
		}
	}
}

void AAshenRaid::Weather(float DeltaSeconds)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	const FLand& Land = LandOf(Def->Key);
	const FVector Eye = Camera->GetCameraLocation();
	const FVector Room(2600.0, 2600.0, 1100.0);
	if (!Motes)
	{
		Motes = NewObject<UInstancedStaticMeshComponent>(this);
		Motes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Motes->SetCanEverAffectNavigation(false);
		Motes->SetCastShadow(false);
		Motes->SetupAttachment(RootComponent);
		Motes->RegisterComponent();
		if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow")))
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Paint, Motes);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Hex(Land.Mote));
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Hex(Land.Mote));
			Own->SetScalarParameterValue(TEXT("Power"), Land.Lie == 2 ? 0.35f : Land.Lie == 0 ? 0.25f : 2.5f);
			Motes->SetMaterial(0, Own);
		}
		TArray<FTransform> None;
		None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Land.Lie == 2 ? 260 : Land.Lie == 0 ? 90 : 130);
		Motes->AddInstances(None, false, true);
		for (int32 Index = 0; Index < None.Num(); ++Index)
		{
			MotePlaces.Add(FVector4(Eye.X + FMath::FRandRange(-Room.X, Room.X), Eye.Y + FMath::FRandRange(-Room.Y, Room.Y), Middle.Z + FMath::FRandRange(0.0, Room.Z), FMath::FRand()));
		}
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Wind = Land.Lie == 2 ? FVector(260.0, 90.0, -210.0) : Land.Lie == 1 ? FVector(420.0, 60.0, 14.0) : Land.Lie == 3 ? FVector(12.0, 8.0, 14.0) : FVector(150.0, 40.0, 5.0);
	TArray<FTransform> Placed;
	Placed.Reserve(MotePlaces.Num());
	for (FVector4& Mote : MotePlaces)
	{
		FVector Place(Mote.X, Mote.Y, Mote.Z);
		Place += (Wind * (0.7 + 0.6 * Mote.W) + FVector(FMath::Sin(Now * 1.3 + Mote.W * 40.0), FMath::Cos(Now * 1.1 + Mote.W * 60.0), FMath::Sin(Now + Mote.W * 30.0) * 0.5) * 45.0) * DeltaSeconds;
		// Whatever is left behind comes round again on the other side.
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Off = Place[Axis] - Eye[Axis];
			Place[Axis] += Off > Room[Axis] ? -2.0 * Room[Axis] : Off < -Room[Axis] ? 2.0 * Room[Axis] : 0.0;
		}
		Place.Z = Place.Z < Middle.Z + 2.0 ? Middle.Z + Room.Z : Place.Z > Middle.Z + Room.Z ? Middle.Z + 4.0 : Place.Z;
		Mote = FVector4(Place, Mote.W);
		Placed.Add(FTransform(FQuat::Identity, Place, FVector((Land.Lie == 2 ? 0.035 : 0.022) * (0.6 + 0.8 * Mote.W) * FMath::Clamp((FVector::Dist(Place, Eye) - 110.0) / 260.0, 0.0, 1.0))));
	}
	Motes->BatchUpdateInstancesTransforms(0, Placed, true, true, true);
}

// ---- the fight

void AAshenRaid::RaiseBoss()
{
	Frame = NewObject<USceneComponent>(this);
	Frame->SetupAttachment(RootComponent);
	Frame->RegisterComponent();
	Body = NewObject<UAshenRaidBody>(this);
	Body->RegisterComponent();
	Body->Wear(Frame, Def->Key, Def->Scale * (1.f + .04f * FMath::Max(Tier - 1, 0)), 0.f, false, Tier);
	if (Tier > 1 && !Body->HasOwnFace())
	{
		Body->Steep(Face->Dye);
	}

	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	At = FVector2D(90.0, 0.0);
	Boss = BossClass ? GetWorld()->SpawnActor<ACharacter>(BossClass, FTransform(FRotator(0.f, 180.f, 0.f), World(At, 420.f)), How) : nullptr;
	if (!Boss)
	{
		return;
	}
	// The Blueprint enemy lends its health and its way of being hit; everything seen and done is here.
	Boss->GetCapsuleComponent()->SetCapsuleSize(250.f, 400.f);
	Boss->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Boss->GetCharacterMovement()->DisableMovement();
	Boss->GetCharacterMovement()->GravityScale = 0.f;
	Boss->Tags.Add(TEXT("AshenHeavy"));
	TInlineComponentArray<USceneComponent*> Pieces(Boss);
	for (USceneComponent* Piece : Pieces)
	{
		if (Piece != Boss->GetRootComponent())
		{
			Piece->SetVisibility(false);
		}
	}
	if (UStaticMeshComponent* Any = Boss->FindComponentByClass<UStaticMeshComponent>())
	{
		Any->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Boss->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UAshenMonsterComponent* Look = NewObject<UAshenMonsterComponent>(Boss);
	Look->RegisterComponent();
	Look->DisplayName = FString(Def->Name) + TEXT(", ") + Face->Title;
	Look->Race = TEXT("raid");
}

bool AAshenRaid::Able() const
{
	return !bOver && AshenCombat::IsAlive(Boss) && Down <= 0.f;
}

FName AAshenRaid::GetKey() const
{
	return Def ? FName(Def->Key) : FName();
}

bool AAshenRaid::IsFighting() const
{
	return bAwake && !bOver;
}

void AAshenRaid::Zone(const FVector2D& Place, float After, float Radius, float Hurt)
{
	Zones.Add({ Place, After, After, Radius, Hurt, Casting });
	Fresh.Add(Zones.Last());
}

void AAshenRaid::Boom(const FVector2D& Place, float Radius)
{
	const FAshenLook Look = Hue();
	AAshenSparks::Play(GetWorld(), World(Place, 30.f), EAshenSpell::Nova, FMath::Min(Radius, 420.f) * Px, 0.f, nullptr, &Look);
}

void AAshenRaid::Clear()
{
	Zones.Reset();
	ClearThings();
	Safe.Reset();
	Coming.RemoveAll([](const FLater& Each) { return !Each.bLong; });
	for (FProp& Each : Falling)
	{
		if (Each.Mesh.IsValid())
		{
			Each.Mesh->DestroyComponent();
		}
	}
	Falling.Reset();
	Casting = NAME_None;
	Pull = Push = 0.f;
	Seeds.Reset();
	ShadesFor = 0.f;
	DashFor = WheelFor = -1.f;
}

void AAshenRaid::Stagger(float Amount)
{
	if (Down <= 0.f)
	{
		Reeling = FMath::Min(100.f, Reeling + Amount);
	}
}

void AAshenRaid::Fall(float Seconds, const FString& Words)
{
	Clear();
	Down = Seconds;
	Reeling = 100.f;
	if (UAshenMonsterComponent* Look = Boss ? Boss->FindComponentByClass<UAshenMonsterComponent>() : nullptr)
	{
		Look->Vulnerable = Seconds;
		Look->VulnerableBy = 0.3f;
	}
	Boom(At, 170);
	AshenVoice::Play(this, TEXT("fall"));
	Tell(Words + TEXT("  ") + Def->Name + TEXT(" is down: everything you have!"), 3.f);
}

void AAshenRaid::Share(float Part)
{
	APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Game)
	{
		return;
	}
	const float Armor = FMath::Min(Game->Totals().Armor, 75.f) / 100.f;
	AshenCombat::Hurt(Hero, AshenCombat::GetNumber(Hero, TEXT("Max HP"), 10.0) * Part / (1.f - Armor), Boss);
}

int32 AAshenRaid::Moveset() const
{
	return FMath::Min(Moves().Num(), 2 + Phase + (FloorNumber >= 60 || Tier > 1 ? 1 : 0) + (Tier <= 1 && Def->Key == FString(TEXT("hrim")) ? 1 : 0));
}

const TArray<const TCHAR*>& AAshenRaid::Moves() const
{
	return Face && Face->Moves.Num() ? Face->Moves : Def->Moves;
}

FAshenLook AAshenRaid::Hue() const
{
	return FAshenLook::Of(Face ? Face->Element : Def->Element);
}

float AAshenRaid::Buried() const
{
	if (Casting != TEXT("burrow"))
	{
		return 0.f;
	}
	const float T = CastFor;
	if (T < 1.f)
	{
		return Rise(.1, 1, T);
	}
	const int32 Dives = FMath::RoundToInt((CastTime - 1.5f) / 2.3f), K = FMath::FloorToInt((T - 1.f) / 2.3f);
	const float U = T - 1.f - K * 2.3f;
	if (K >= Dives)
	{
		return 0.f;
	}
	const float Out = Rise(2.02, 2.18, U);
	return K == Dives - 1 ? 1.f - Out : 1.f - .62f * Out * (1.f - Rise(2.22, 2.3, U));
}

bool AAshenRaid::Sheltered(const FSafe& Stone) const
{
	const FVector2D Way = HeroAt() - At;
	const double Length = FMath::Max(Way.Size(), 1.0), Along = FVector2D::DotProduct(Stone.At - At, Way) / Length;
	if (Along < 0.0 || Along > Length + 6.0)
	{
		return false;
	}
	return FMath::Abs(FVector2D::CrossProduct(Stone.At - At, Way)) / Length < Stone.Radius * .95 && Length - Along < 230.0;
}

int32 AAshenRaid::Living(int32 Kind) const
{
	int32 Count = 0;
	for (const FYoung& Each : Young)
	{
		Count += Each.Kind == Kind && AshenCombat::IsAlive(Each.Who.Get()) ? 1 : 0;
	}
	return Count;
}

void AAshenRaid::CallYoung(int32 Kind, int32 Count, float Away)
{
	const FAshenCombatantRow Base = AshenData::Row<FAshenCombatantRow>(TEXT("DT_GameCombatants"), TEXT("Skeleton"));
	for (int32 Index = 0; Index < Count && MonsterClass; ++Index)
	{
		const double Angle = Index * UE_DOUBLE_TWO_PI / Count;
		const FVector2D Place = Within(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Away, 40);
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACharacter* One = GetWorld()->SpawnActor<ACharacter>(MonsterClass, FTransform(FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f), World(Place, 100.f)), How);
		if (!One)
		{
			continue;
		}
		const float Health = FMath::RoundToFloat(Base.Health * (1.f + 0.12f * (FloorNumber - 1)) * (Kind == 4 ? 3.6f : Kind == 1 ? 1.2f : 0.9f) * (1.f + .15f * FMath::Max(Tier - 1, 0)));
		AshenCombat::SetNumber(One, TEXT("Max HP"), Health);
		AshenCombat::SetNumber(One, TEXT("Current HP"), Health);
		UAshenMonsterComponent* Look = NewObject<UAshenMonsterComponent>(One);
		Look->RegisterComponent();
		Look->DisplayName = Kind == 4 ? (Def->Key == FString(TEXT("vhool")) ? TEXT("Drowned Sister") : TEXT("Buried King")) : Kind == 1 ? (Tier == 3 ? TEXT("Risen Dead") : TEXT("Watchman of the Hill")) : Kind == 2 ? TEXT("Sunspawn") : TEXT("Hatchling");
		Look->Role = TEXT("grunt");
		Look->ChaseSpeed = 330.f;
		Look->DamageScale = 1.f + 0.07f * (FloorNumber - 1);
		if (Kind == 1 || Kind == 4)
		{
			Look->Race = TEXT("skeleton");
			Look->Role = Kind == 4 ? TEXT("brute") : TEXT("grunt");
			Look->bLeads = Kind == 4;
			Look->Arms = AshenArmsFor(TEXT("skeleton"), Look->Role, FloorNumber);
			Look->Dress(FColor(255, 208, 112));
			One->SetActorScale3D(One->GetActorScale3D() * (Kind == 4 ? 1.45f : 1.f));
		}
		else
		{
			Look->Race = Kind == 2 ? TEXT("sunspawn") : TEXT("hatchling");
			One->GetMesh()->SetVisibility(false, false);
			TInlineComponentArray<UStaticMeshComponent*> Bones(One);
			for (UStaticMeshComponent* Bone : Bones)
			{
				Bone->SetVisibility(false, false);
			}
			UAshenRaidBody* Small = NewObject<UAshenRaidBody>(One);
			Small->RegisterComponent();
			Small->Wear(One->GetRootComponent(), Kind == 2 ? TEXT("ash") : TEXT("vhool"), Kind == 2 ? 0.72f : 0.5f, -One->GetSimpleCollisionHalfHeight(), true);
		}
		Boom(Place, 40);
		Young.Add({ One, Kind });
	}
}

bool AAshenRaid::TryMove(FName Move)
{
#if WITH_EDITOR
	if (!Boss || bOver || !WordsOf(Move))
	{
		return false;
	}
	bAwake = true;
	Clear();
	Phase = FMath::Max(Phase, 2);
	Casting = Move;
	CastFor = 0.f;
	CastTime = StartMove(Move);
	Open(Move);
	return true;
#else
	return false;
#endif
}

FString AAshenRaid::Describe() const
{
	return FString::Printf(TEXT("%s boss %.0f/%.0f phase %d move %s %.1f/%.1f zones %d safe %d young %d reeling %.0f down %.1f dig %.2f at %.0f,%.0f hero %.0f,%.0f over %d"), Def ? Def->Name : TEXT("none"),
		AshenCombat::GetNumber(Boss, TEXT("Current HP")), AshenCombat::GetNumber(Boss, TEXT("Max HP")), Phase + 1, *Casting.ToString(), CastFor, CastTime, Zones.Num(), Safe.Num(), Living(1) + Living(2) + Living(3), Reeling, Down, Buried(),
		At.X, At.Y, HeroAt().X, HeroAt().Y, bOver ? 1 : 0);
}

FVector AAshenRaid::SafePlace() const
{
	if (Casting == TEXT("doors"))
	{
		return World(At + FVector2D(FMath::Cos(Door), FMath::Sin(Door)) * 260.0, 100.f);
	}
	for (const FSeed& Each : Seeds)
	{
		if (!Each.bOut)
		{
			return World(Each.At, 100.f);
		}
	}
	if (Safe.IsEmpty())
	{
		for (const FWell& Each : Wells)
		{
			if (Each.Back <= 0.f && Burden > .4f)
			{
				return World(Each.At, 100.f);
			}
		}
		return World(HeroAt(), 100.f);
	}
	FVector2D Place = Safe[0].At;
	if (Casting == TEXT("menhirs") || Casting == TEXT("deepfreeze"))
	{
		Place += (Place - At).GetSafeNormal() * 80.0;
	}
	return World(Place, 100.f);
}

void AAshenRaid::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Def || !Hero)
	{
		return;
	}
	UAshenKitComponent* Kit = Hero->FindComponentByClass<UAshenKitComponent>();
	if (!bPlaced)
	{
		if (!Kit)
		{
			return;
		}
		bPlaced = true;
		const FVector Start = World(FVector2D(-FieldX * 0.88, 0.0), Hero->GetSimpleCollisionHalfHeight() + 4.f);
		Hero->SetActorLocationAndRotation(Start, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		if (APlayerController* Controller = Cast<APlayerController>(Hero->GetController()))
		{
			Controller->SetControlRotation(FRotator(2.f, 0.f, 0.f));
			if (UFunction* SetRespawn = Controller->FindFunction(TEXT("Set Respawn Transform")))
			{
				FTransform Parameters(FRotator::ZeroRotator, Start);
				Controller->ProcessEvent(SetRespawn, &Parameters);
			}
		}
		Kit->GatherCompany();
		Kit->ShowCard(Def->Where, FString(FAshenRaidTier::Rank(Tier)) + TEXT(": ") + Face->Title);
		return;
	}
	// The size of its health comes from how hard the hero hits, once they are dressed for it.
	if (Boss && AshenCombat::GetNumber(Boss, TEXT("Max HP")) > 0.0 && Boss->Tags.Num() && !Boss->ActorHasTag(TEXT("AshenSized")))
	{
		Boss->Tags.Add(TEXT("AshenSized"));
		// How hard they are is the player's own choice, and more of them make it harder still.
		const int32 Hard = AshenUi::Choices().Raids;
		const float Health = FMath::Max(40.f, FMath::RoundToFloat(Kit ? Kit->Pace() * (Tier <= 0 ? 230.f : Tier == 1 ? 520.f : Tier == 2 ? 690.f : 880.f) * (Hard <= 0 ? 0.85f : Hard == 1 ? 1.f : 1.2f) * AshenThreat::CompanyHealth(this) : 400.f));
		AshenCombat::SetNumber(Boss, TEXT("Max HP"), Health);
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), Health);
		SeenHP = Health;
		Power = (Tier <= 0 ? 1.2f : Tier == 1 ? 2.0f : Tier == 2 ? 2.5f : 3.0f) * (Hard <= 0 ? 0.72f : Hard == 1 ? 1.f : 1.3f) * AshenThreat::CompanyHarm(this);
		Haste = Hard <= 0 ? 1.f : Hard == 1 ? 0.74f : 0.58f;
	}
	Weather(DeltaSeconds);

	// Nobody leaves the field but by the way they came.
	const FVector2D Stands = HeroAt();
	const double Out = FMath::Sqrt(FMath::Square(Stands.X / FieldX) + FMath::Square(Stands.Y / FieldY));
	if (Out > 0.985)
	{
		Hero->SetActorLocation(World(Stands * (0.985 / Out), Hero->GetActorLocation().Z - Middle.Z), false, nullptr, ETeleportType::TeleportPhysics);
	}

	if (Boss && !bOver && Buried() < .5f && FVector2D::Distance(Stands, At) < 82.0)
	{
		// Nobody stands inside it.
		const FVector2D Away = (Stands - At).GetSafeNormal();
		Hero->AddActorWorldOffset(FVector(Away.IsNearlyZero() ? FVector2D(-1.0, 0.0) : Away, 0.0) * 620.f * DeltaSeconds, true);
	}
	if (bOver)
	{
		OverFor += DeltaSeconds;
	}
	else if (!AshenCombat::IsAlive(Hero))
	{
		Lost();
	}
	else if (bAwake && Boss && !AshenCombat::IsAlive(Boss))
	{
		Won();
	}
	// The template puts a fallen hero back on their feet; this one is on the way home all the same.
	if (bLost && OverFor > 3.6f && OverFor < 100.f)
	{
		// Falling costs the attempt, and nothing else.
		OverFor = 100.f;
		UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true);
		return;
	}
	if (!bOver)
	{
		Fight(DeltaSeconds);
		Dress();
	}
	else if (Things.Num() && OverFor < .1f)
	{
		ClearThings();
	}
	MoveThings(DeltaSeconds);
	PoseBoss(DeltaSeconds);
	DrawZones();
}

void AAshenRaid::Fight(float DeltaSeconds)
{
	ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UAshenMonsterComponent* Look = Boss ? Boss->FindComponentByClass<UAshenMonsterComponent>() : nullptr;
	if (!Hero || !Look)
	{
		return;
	}
	// Its own thoughts are put away: it moves as it is told.
	if (AAIController* AI = Cast<AAIController>(Boss->GetController()))
	{
		if (UBrainComponent* Mind = AI->FindComponentByClass<UBrainComponent>(); Mind && Mind->IsRunning())
		{
			Mind->StopLogic(TEXT("raid"));
		}
	}
	const double Now = AshenCombat::GetNumber(Boss, TEXT("Current HP")), Most = FMath::Max(AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0), 1.0);
	const FVector2D To = HeroAt() - At;
	const double Far = To.Size();
	if (!bAwake)
	{
		Waited += DeltaSeconds;
		if (Far < 560.0 || Now < SeenHP || Waited > 12.f)
		{
			bAwake = true;
			AshenVoice::Play(this, TEXT("danger"));
			if (UAshenKitComponent* Kit = Hero->FindComponentByClass<UAshenKitComponent>())
			{
				Kit->ShowCard(Def->Name, Face->Title);
			}
			Tell(FString::Printf(TEXT("\"%s\""), Def->Says), 7.f);
			if (Face->Law != EAshenLaw::None)
			{
				Coming.Add({ 5.f, [this] { Tell(FString(Face->LawName) + TEXT(". ") + Face->LawTip, 8.f); }, true });
			}
		}
		SeenHP = Now;
		return;
	}
	FightFor += DeltaSeconds;
	for (int32 Index = Coming.Num() - 1; Index >= 0; --Index)
	{
		Coming[Index].In -= DeltaSeconds;
	}
	for (int32 Index = 0; Index < Coming.Num();)
	{
		if (Coming[Index].In <= 0.f)
		{
			const TFunction<void()> Do = MoveTemp(Coming[Index].Do);
			Coming.RemoveAt(Index);
			Do();
		}
		else
		{
			++Index;
		}
	}
	// Marked ground.
	int32 Shown = 0;
	TArray<FVector2D, TInlineAllocator<8>> Landed;
	const FVector2D Stands = HeroAt();
	const bool bRolling = AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0;
	float Worst = 0.f;
	for (int32 Index = Zones.Num() - 1; Index >= 0; --Index)
	{
		FZone& Each = Zones[Index];
		Each.Left -= DeltaSeconds;
		if (Each.Left > 0.f)
		{
			continue;
		}
		if (FVector2D::Distance(Stands, Each.At) < Each.Radius + 5.0 && !bRolling)
		{
			Worst = FMath::Max(Worst, Each.Hurt);
		}
		if (Shown < 7 && !Landed.ContainsByPredicate([&Each](const FVector2D& Had) { return FVector2D::Distance(Had, Each.At) < 130.0; }))
		{
			// Spread over the ground that goes, not heaped in one corner of it.
			++Shown;
			Landed.Add(Each.At);
			const FAshenLook Colour = Hue();
			Burst(Each.At, FMath::Clamp(Each.Radius, 45.f, 150.f), Each.Radius > 100.f ? 1.5f : 1.f);
			if (Shown < 3)
			{
				AshenVoice::PlayAt(this, FString(TEXT("land_")) + Colour.Element.ToString(), World(Each.At), 0.7f);
				Quake(World(Each.At), .55f);
			}
		}
		if (Face->Law == EAshenLaw::Embers && Pools.Num() < 9 && (Casting == TEXT("slams") || Casting == TEXT("tower")) && Each.Radius >= 40.f)
		{
			// The moor keeps the fire where it was struck.
			Pools.Add({ Each.At, Each.Radius * .85f, 15.f, .5f });
			const FAshenLook Fire = Hue();
			AAshenSparks::Play(GetWorld(), World(Each.At, 6.f), EAshenSpell::Field, Each.Radius * .85f * Px, 15.f, nullptr, &Fire);
		}
		Zones.RemoveAtSwap(Index);
	}
	if (Worst > 0.f)
	{
		// One blow however many circles meet under them; heavier for whoever came too soon.
		UAshenGame* Game = UAshenGame::Get(this);
		const float Behind = Game ? FMath::Clamp(1.f + 0.02f * (FloorNumber * 1.1f - Game->Hero().Level), 0.7f, 2.f) : 1.f;
		const float Armor = Game ? FMath::Min(Game->Totals().Armor, 75.f) / 100.f : 0.f;
		const float Part = FMath::Min(0.115f * Worst * Power * Behind * (bBerserk ? 2.f : 1.f), bBerserk ? 1.f : 0.85f);
		AshenCombat::Hurt(Hero, AshenCombat::GetNumber(Hero, TEXT("Max HP"), 10.0) * Part / (1.f - Armor * 0.6f), Boss);
	}
	// Its young burst where they fall.
	for (FYoung& Each : Young)
	{
		if (!Each.bBurst && Each.Kind > 1 && Each.Who.IsValid() && !AshenCombat::IsAlive(Each.Who.Get()))
		{
			Each.bBurst = true;
			Zone(Local(Each.Who->GetActorLocation()), 1.25f, Each.Kind == 2 ? 74 : 70, Each.Kind == 2 ? 1.3f : 1.2f);
		}
	}

	// Blows and stuns go into its stagger.
	if (Look->Stun > 0.f)
	{
		Stagger(3.f + Look->Stun * 5.f);
		ChantStuns += Casting == TEXT("doom") ? .05f + Look->Stun * .06f : 0.f;
		Look->Stun = 0.f;
	}
	if (Look->Root > 0.f)
	{
		Stagger(4.f);
		Look->Root = 0.f;
	}
	Look->Fear = 0.f;
	if (Now < SeenHP)
	{
		Stagger((SeenHP - Now) / Most * 170.f);
	}
	SeenHP = Now;
	// Nothing reaches it under the sand, on the wing, or behind its guard.
	const float Deep = InTheAir() || Living(4) > 0 ? 1.f : Buried();
	if (Deep > .7f)
	{
		Look->Vulnerable = 0.1f;
		Look->VulnerableBy = -.96f;
	}
	else if (Look->VulnerableBy < 0.f)
	{
		Look->Vulnerable = Look->VulnerableBy = 0.f;
	}

	Rule(DeltaSeconds);
	if (Down > 0.f)
	{
		Down -= DeltaSeconds;
		Reeling = FMath::Max(0.f, Down / 6.f * 100.f);
		if (Down <= 0.f)
		{
			Down = Reeling = 0.f;
			Gap = 1.6f;
		}
		return;
	}
	const FMoveWords* Words = WordsOf(Casting);
	if (Reeling >= 100.f && Turning <= 0.f && !(Words && Words->bAnswer))
	{
		Fall(6.f, TEXT("Staggered!"));
		return;
	}
	if (Turning > 0.f)
	{
		Turning -= DeltaSeconds;
		return;
	}
	// Five phases, each opening with whatever is new.
	constexpr int32 Phases = 5;
	const double Next = 1.0 - (Phase + 1.0) / Phases;
	if (Phase < Phases - 1 && Now <= Most * Next && !(Words && Words->bAnswer))
	{
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Max(Now, Most * (Next - .01)));
		SeenHP = AshenCombat::GetNumber(Boss, TEXT("Current HP"));
		++Phase;
		Clear();
		Turning = 2.f;
		Power *= 1.08f;
		Gap = 1.2f;
		NextMove = Moveset() - 1;
		LastUsed.Remove(Moves()[NextMove]);
		const FMoveWords* New = WordsOf(Moves()[NextMove]);
		Tell(FString::Printf(TEXT("%s: phase %d of %d. New: %s."), Def->Name, Phase + 1, Phases, New ? New->Name : TEXT("")), 3.5f);
		Boom(At, 200);
		AshenVoice::Play(this, TEXT("danger"));
		return;
	}
	if (!bBerserk && FightFor > (Tier <= 1 ? 780.f : 660.f))
	{
		bBerserk = true;
		Tell(FString(Def->Name) + TEXT(" goes BERSERK. End it now!"), 5.f);
		Boom(At, 300);
	}

	// The pull, the gale and the hunt under the sand.
	const float Stride = FMath::Max(Hero->GetCharacterMovement()->MaxWalkSpeed, 300.f);
	if (Pull > 0.f)
	{
		Pull -= DeltaSeconds;
		if (Far > Bulk + 14)
		{
			Hero->AddActorWorldOffset(FVector(-To.GetSafeNormal(), 0.0) * Stride * .62f * DeltaSeconds, true);
		}
	}
	if (Push > 0.f)
	{
		Push -= DeltaSeconds;
		if (Push < 2.9f)
		{
			Hero->AddActorWorldOffset(FVector(To.GetSafeNormal(), 0.0) * Stride * .6f * DeltaSeconds, true);
		}
	}
	if (WheelFor >= 0.f)
	{
		WheelFor += DeltaSeconds;
		const double U = FMath::Min(1.f, WheelFor / WheelTime), V = U * U * (3.0 - 2.0 * U);
		const FVector2D Was = At;
		At = WheelFrom * FMath::Square(1.0 - V) + WheelBy * 2.0 * V * (1.0 - V) + DashFrom * V * V;
		// It looks where it is going, and comes round onto the line as it reaches it.
		const FVector2D Going = (At - Was).SizeSquared() > 0.01 ? (At - Was).GetSafeNormal() : (DashTo - DashFrom).GetSafeNormal();
		const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(Going.Y, Going.X)), Line = FMath::RadiansToDegrees(FMath::Atan2(DashTo.Y - DashFrom.Y, DashTo.X - DashFrom.X));
		const float Aim = Wanted + FMath::FindDeltaAngleDegrees(Wanted, Line) * FMath::SmoothStep(0.55f, 0.95f, static_cast<float>(U));
		Facing = FMath::UnwindDegrees(Facing + FMath::FindDeltaAngleDegrees(Facing, Aim) * (1.f - FMath::Exp(-DeltaSeconds * (5.f + 9.f * static_cast<float>(U)))));
		if (U >= 1.0)
		{
			WheelFor = -1.f;
			At = DashFrom;
			Facing = Line;
		}
	}
	if (DashFor >= 0.f)
	{
		DashFor += DeltaSeconds;
		const float U = FMath::Min(1.f, DashFor / DashTime);
		At = FMath::Lerp(DashFrom, DashTo, static_cast<double>(U));
		if (U >= 1.f)
		{
			DashFor = -1.f;
		}
	}

	if (!Casting.IsNone())
	{
		CastFor += DeltaSeconds;
		if (Casting == TEXT("doom"))
		{
			// The chant breaks at a set share of its health in damage, or on stuns.
			const int32 Deeper = FMath::Max(1, FloorNumber / 10);
			Broken = FMath::Clamp((ChantHP - Now) / (Most * (.036 + .0012 * Deeper)) + ChantStuns, 0.0, 1.0);
			if (Broken >= 1.f)
			{
				Fall(5.f, TEXT("Chant broken!"));
				return;
			}
		}
		for (FSafe& Each : Safe)
		{
			if (Casting == TEXT("lastlight"))
			{
				Each.Radius = (Tier > 1 ? 100.f : 120.f) - 58.f * FMath::Clamp((CastFor / CastTime - .15f) / .7f, 0.f, 1.f);
			}
		}
		if (CastFor >= CastTime)
		{
			const FName Done = Casting;
			Casting = NAME_None;
			Gap = FMath::Max(Haste < .7f ? .7f : .85f, (4.f - .42f * Phase - .008f * FloorNumber) * (Tier <= 1 ? 1.f : Tier == 2 ? .72f : .55f) * Haste);
			EndMove(Done);
			Close(Done);
		}
		if (Casting == TEXT("beam"))
		{
			// The beams turn, slowly at first; whoever is caught in one is burned by it.
			const float Speed = (.42f + .05f * Phase + .08f * Tier) * FMath::Clamp((CastFor - 1.2f) / 1.4f, 0.f, 1.f);
			BeamAt += BeamWay * Speed * DeltaSeconds;
			UntilBite -= DeltaSeconds;
			const int32 Arms = Phase >= 3 ? 3 : 2;
			for (int32 K = 0; K < Arms && CastFor > 1.2f && UntilBite <= 0.f; ++K)
			{
				const double Angle = BeamAt + K * UE_DOUBLE_TWO_PI / Arms;
				const FVector2D Way(FMath::Cos(Angle), FMath::Sin(Angle));
				if (FVector2D::DotProduct(To, Way) > 60.0 && FMath::Abs(FVector2D::CrossProduct(To, Way)) < 25.0 && !bRolling)
				{
					UntilBite = .55f;
					Share(.16f * FMath::Min(Power, 2.f));
				}
			}
		}
		else if (Casting == TEXT("seeds"))
		{
			for (FSeed& Each : Seeds)
			{
				if (!Each.bOut && FVector2D::Distance(HeroAt(), Each.At) < 46.0)
				{
					Each.bOut = true;
					const FAshenLook Colour = Hue();
					AAshenSparks::Play(GetWorld(), World(Each.At, 60.f), EAshenSpell::ShotBurst, 160.f, 0.f, nullptr, &Colour);
					AshenVoice::Play(this, TEXT("hit_stone"), .6f);
				}
			}
			if (Seeds.Num() && !Seeds.ContainsByPredicate([](const FSeed& Each) { return !Each.bOut; }))
			{
				Tell(TEXT("Every seed is out"), 2.f);
				CastFor = CastTime;
			}
		}
		// The great ones do not stand idle while they cast.
		if (Tier >= 2 && Far < Bulk + 45 && Swing < 0.f && (Casting == TEXT("crawl") || Casting == TEXT("lanes") || Casting == TEXT("kings") || Casting == TEXT("watch") || Casting == TEXT("brood") || Casting == TEXT("clutch")))
		{
			UntilSwing -= DeltaSeconds;
			if (UntilSwing <= 0.f)
			{
				Swing = 0.f;
				bSwung = false;
				++Blows;
				UntilSwing = 2.4f;
			}
		}
		return;
	}

	Gap -= DeltaSeconds;
	if (Gap <= 0.f)
	{
		const int32 Known = Moveset();
		FName Move = Moves()[NextMove++ % Known];
		for (int32 Try = 0; Try < Known && Between(Move) > FightFor - (LastUsed.Contains(Move) ? LastUsed[Move] : -999.f); ++Try)
		{
			Move = Moves()[NextMove++ % Known];
		}
		LastUsed.Add(Move, FightFor);
		Casting = Move;
		CastFor = 0.f;
		Swing = -1.f;
		++Blows;
		CastTime = StartMove(Move);
		Open(Move);
		if (const FMoveWords* Said = WordsOf(Move); Said && Said->bAnswer)
		{
			AshenVoice::Play(this, TEXT("danger"), 0.8f);
		}
		return;
	}
	// Between casts it closes in and swings.
	// It is slow to begin to turn, and slow to stop: that is what makes it heavy.
	const float Off = FMath::FindDeltaAngleDegrees(Facing, FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
	FacingPace = FMath::FInterpTo(FacingPace, FMath::Clamp(Off * 2.2f, -1.f, 1.f) * FMath::Min(FMath::Abs(Off) * 2.f, 68.f + 9.f * Tier), DeltaSeconds, 3.2f);
	Facing += FacingPace * DeltaSeconds;
	if (Far > Bulk + 25)
	{
		Pace = FMath::FInterpTo(Pace, (70.f + 9.f * Tier) * (bBerserk ? 1.25f : 1.f) * FMath::Clamp(1.15f - FMath::Abs(Off) / 90.f, .15f, 1.f), DeltaSeconds, 1.8f);
		At = Within(At + To.GetSafeNormal() * FMath::Min(Pace * DeltaSeconds, Far - Bulk - 20), 40);
		Stage[0] = 1.f;
	}
	UntilSwing -= DeltaSeconds;
	if (UntilSwing <= 0.f && Far < Bulk + 45)
	{
		Swing = 0.f;
		bSwung = false;
		++Blows;
		UntilSwing = (Tier <= 1 ? 2.4f : Tier == 2 ? 1.9f : 1.6f) * (0.35f + 0.65f * Haste);
	}
}

void AAshenRaid::PoseBoss(float DeltaSeconds)
{
	if (!Body || !Frame)
	{
		return;
	}
	const bool bAlive = !bOver || !Boss || AshenCombat::IsAlive(Boss);
	if (Swing >= 0.f)
	{
		Swing += DeltaSeconds / 1.25f;
		if (!bSwung && Swing > .54f)
		{
			bSwung = true;
			ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
			const FVector2D To = HeroAt() - At;
			const FVector2D Ahead(FMath::Cos(FMath::DegreesToRadians(Facing)), FMath::Sin(FMath::DegreesToRadians(Facing)));
			AshenVoice::PlayAt(this, TEXT("swing_heavy"), World(At), 1.2f);
			FAshenLook Arc = Hue();
			Arc.Way = FRotator(0.f, Facing, 0.f);
			Arc.Blow = Body->Pose.Style == 1 ? 1 : 0;
			Arc.Beat = Blows;
			for (int32 Claw = 0; Claw < 3; ++Claw)
			{
				AAshenSparks::Play(GetWorld(), World(At, 150.f + Claw * 80.f), EAshenSpell::Slash, (Bulk + 40.f + Claw * 16.f) * Px, 0.f, nullptr, &Arc);
			}
			if (Hero && !bOver && To.Size() < Bulk + 62 && FVector2D::DotProduct(To.GetSafeNormal(), Ahead) > .35)
			{
				AshenCombat::Hurt(Hero, AshenCombat::GetNumber(Hero, TEXT("Max HP"), 10.0) * .13f * Power * (bBerserk ? 2.f : 1.f), Boss);
			}
		}
		if (Swing >= 1.f)
		{
			Swing = -1.f;
		}
	}
	const float T = Casting.IsNone() ? 0.f : FMath::Clamp(CastFor / CastTime, 0.f, 1.f);
	const FName K = Casting;
	const float Bell = Rise(0, .18, T) * (1.f - Rise(.86, 1, T));
	const bool bCast = !K.IsNone();
	const bool bWalks = Stage[0] > 0.f && !bCast && Down <= 0.f;
	Stage[0] = 0.f;
	FAshenRaidPose& P = Body->Pose;
	auto Ease = [DeltaSeconds](float& Value, float Wanted, float Speed) { Value = FMath::FInterpTo(Value, Wanted, DeltaSeconds, Speed); };
	P.Time += DeltaSeconds;
	Ease(P.Move, bWalks ? 1.f : 0.f, 5.f);
	P.Phase = FMath::Fmod(P.Phase + DeltaSeconds * 2.7f * P.Move, UE_TWO_PI * 2.f);
	P.Attack = FMath::Max(Swing, 0.f);
	P.Side = Blows % 2 ? -1.f : 1.f;
	P.Style = Blows % 3 == 2 ? 1 : 0;
	Beat(P);
	const FVector2D ToHero = HeroAt() - At;
	Ease(P.Look, bAlive ? FMath::DegreesToRadians(FMath::Clamp(FMath::FindDeltaAngleDegrees(Facing, FMath::RadiansToDegrees(FMath::Atan2(ToHero.Y, ToHero.X))), -70.f, 70.f)) * -1.f : 0.f, 3.f);
	Ease(P.Bend, FMath::Clamp(FacingPace / 60.f, -1.f, 1.f) * -1.f, 4.f);
	Ease(P.Lean, bWalks ? 1.f : 0.f, 2.f);
	// Up in a few strong beats after a crouch, and down with the wings held against the fall.
	Aloft = FMath::FInterpConstantTo(Aloft, InTheAir() && CastFor > .28f ? 1.f : 0.f, DeltaSeconds, InTheAir() ? .55f + 1.5f * FMath::Sin(PI * FMath::Clamp(Aloft, .05f, .95f)) : .8f + 2.2f * FMath::Min(Aloft * 2.5f, 1.f));
	P.Aloft = Aloft;
	{
		const bool bPass = DashFor >= 0.f && InTheAir(), bRising = InTheAir() && Aloft < .9f;
		const float Turned = FMath::FindDeltaAngleDegrees(LastFacing, Facing) / FMath::Max(DeltaSeconds, .001f);
		LastFacing = Facing;
		const float Was = Height();
		Ease(Stoop, bPass && K == TEXT("flight") ? FMath::Sin(PI * FMath::Clamp(DashFor / DashTime, 0.f, 1.f)) : 0.f, bPass ? 9.f : 4.f);
		// Into the turn with one wing low; nose up as it climbs and down as it stoops.
		Ease(P.Bank, Aloft > .3f ? FMath::Clamp(Turned / 190.f, -.62f, .62f) : 0.f, 3.2f);
		Ease(P.Climb, Aloft > .05f ? FMath::Clamp((Height() - Was) / FMath::Max(DeltaSeconds, .001f) / 2400.f, -.42f, .42f) : 0.f, 5.f);
		Ease(P.Glide, bPass || (WheelFor > WheelTime * .62f) ? 1.f : 0.f, 6.f);
		P.Beat = FMath::Fmod(P.Beat + DeltaSeconds * (bRising ? 7.4f : Aloft > .5f ? 4.3f : 6.2f), UE_TWO_PI);
	}
	if (bCast || Down > 0.f || !bAlive)
	{
		FacingPace = Pace = 0.f;
	}
	// Struck down it sags; dead, it lies.
	Ease(P.Dead, !bAlive ? 1.f : Down > 0.f ? .42f : 0.f, bAlive ? 4.f : 1.4f);
	const bool bRears = Turning > 0.f || K == TEXT("doom") || K == TEXT("lastlight") || K == TEXT("blacktide") || K == TEXT("deepfreeze") || K == TEXT("beam") || K == TEXT("crawl") || (K == TEXT("menhirs") && CastFor > 1.6f) || (K == TEXT("seeds") && CastFor > 1.4f);
	Ease(P.Up, bRears && bAlive ? 1.f : 0.f, 3.f);
	Ease(P.Snap, K == TEXT("brood") || K == TEXT("doom") ? 1.f : 0.f, 6.f);
	Ease(P.Open, K == TEXT("frostbreath") || K == TEXT("snapbreath") || K == TEXT("skybreath") || K == TEXT("doom") || K == TEXT("tongue") || K == TEXT("icefall") || Turning > 0.f ? 1.f : K == TEXT("lure") ? .6f : P.Up * .8f, 7.f);
	SnapFor = FMath::Max(0.f, SnapFor - DeltaSeconds);
	Ease(P.Low, K == TEXT("frostbreath") ? Bell : K == TEXT("snapbreath") ? .75f : 0.f, 6.f);
	Ease(P.Flap, K == TEXT("buffet") || K == TEXT("flight") || K == TEXT("skybreath") ? 1.f : K == TEXT("deepfreeze") ? .25f : 0.f, 5.f);
	Ease(P.Turn, K == TEXT("frostbreath") ? -BreathWay * (-.9f + 1.8f * static_cast<float>(Rise(.1, .7, T))) * Bell
		: K == TEXT("snapbreath") ? -FMath::Clamp(static_cast<float>(FMath::UnwindRadians(BreathAt - FMath::DegreesToRadians(Facing))), -1.75f, 1.75f) : 0.f, K == TEXT("snapbreath") ? 6.5f : 9.f);
	P.Dig = Buried();
	Frame->SetWorldLocationAndRotation(World(At, Height()), FRotator(0.f, Facing, 0.f));
	const FAshenLook Ground = FAshenLook::Of(TEXT("Earth"));
	if (P.Dig < .1f && Aloft < .05f && bAlive)
	{
		// A foot comes down, and the field knows it.
		for (const FVector& Put : Body->Walk(DeltaSeconds))
		{
			if (Def->Key != FString(TEXT("ash")))
			{
				AAshenSparks::Play(GetWorld(), FVector(Put.X, Put.Y, Middle.Z + 60.f), EAshenSpell::Pulse, 190.f, 0.f, nullptr, &Ground);
				AshenVoice::PlayAt(this, TEXT("boom"), Put, .22f);
				Quake(Put, .35f);
			}
		}
	}
	else
	{
		Body->Replant();
	}
	Body->Apply();
	// The shades stand where they were called and do as it does.
	ShadesFor -= DeltaSeconds;
	for (int32 Index = 0; Index < Shades.Num(); ++Index)
	{
		const bool bThere = ShadesFor > 0.f && bAlive;
		ShadeFrames[Index]->SetVisibility(bThere, true);
		if (bThere)
		{
			const FVector2D Toward = HeroAt() - ShadeAt[Index];
			ShadeFrames[Index]->SetWorldLocationAndRotation(World(ShadeAt[Index]), FRotator(0.f, CastFor < .9f ? FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)) : ShadeFrames[Index]->GetComponentRotation().Yaw, 0.f));
			Shades[Index]->Pose = P;
			Shades[Index]->Pose.Foot.Reset();
			Shades[Index]->Pose.Lift.Reset();
			Shades[Index]->Pose.Look = 0.f;
			Shades[Index]->Apply();
		}
	}
	if (Boss && bAlive)
	{
		Boss->SetActorLocationAndRotation(World(At, 402.f - 900.f * FMath::Max(P.Dig - .7f, 0.f) + Height()), FRotator(0.f, Facing, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	}

	// Its light, and the day going out when it drinks it.
	const FName Key(Def->Key);
	const FVector Glow = Key == TEXT("ash") ? Body->Tip(TEXT("sting")) : Key == TEXT("vhool") ? Body->Tip(TEXT("lu2")) : Key == TEXT("hrim") ? Body->Tip(TEXT("jaw")) : World(At, 900.f);
	Heart->SetWorldLocation(Glow);
	if (const APawn* Watcher = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const FVector Beast = World(At, 700.f), Toward = (Watcher->GetActorLocation() - Beast).GetSafeNormal2D();
		Fill->SetWorldLocation(Beast + (Toward * 1250.0) + FVector(-Toward.Y * 420.0, Toward.X * 420.0, 560.0));
		Fill->SetIntensity((Def->Key == FString(TEXT("ash")) ? 900.f : 480.f) * (1.f - .35f * Dim) * (1.f - P.Dig));
		if (!bLit)
		{
			TArray<USceneComponent*> Parts;
			Frame->GetChildrenComponents(true, Parts);
			for (USceneComponent* Each : Parts)
			{
				if (UPrimitiveComponent* Part = Cast<UPrimitiveComponent>(Each))
				{
					Part->SetLightingChannels(true, true, false);
				}
			}
			bLit = Parts.Num() > 0;
		}
	}
	const float Bright = K == TEXT("lastlight") ? 1.f + 2.6f * Rise(0, .5, T) : K == TEXT("lure") ? 1.f + 2.4f * Rise(0, .6, T) : K == TEXT("doom") ? 1.3f + 1.2f * T : 1.f;
	Heart->SetIntensity(260.f * Bright * (1.f - .95f * P.Dead) * (1.f - P.Dig) * (1.f + .08f * FMath::Sin(P.Time * 2.2f)));
	Ease(Dim, K == TEXT("lastlight") ? 1.f : Face->Law == EAshenLaw::Dark && bAwake && !bOver ? .88f : 0.f, 4.f);
	const FLand& Land = LandOf(Def->Key);
	Sun->SetIntensity(Land.SunPower * (1.f - .93f * Dim));
	Air->SetIntensity(Land.AirPower * (1.f - .72f * Dim));
	if (SkyPaint)
	{
		SkyPaint->SetScalarParameterValue(TEXT("Dim"), Dim);
	}
	const FAshenLook Colour = Hue();
	UntilPuff -= DeltaSeconds;
	if (UntilPuff <= 0.f && bAlive && !bOver)
	{
		UntilPuff = .09f;
		if (K == TEXT("frostbreath") && T > .06f && T < .72f)
		{
			// The breath itself, from between her jaws, along the ground that is marked.
			const double Angle = BreathAt + BreathWay * (-1.1 + FMath::Clamp((CastFor - .2f) / 2.4f, 0.f, 1.f) * 2.2);
			const FVector2D Way(FMath::Cos(Angle), FMath::Sin(Angle));
			for (const float Reach : { 330.f, 520.f, 690.f })
			{
				AAshenSparks::Line(GetWorld(), Body->Tip(TEXT("jaw")), World(At + Way * Reach, 40.f), Colour);
				AAshenSparks::Play(GetWorld(), World(At + Way * (Reach + FMath::FRandRange(-60.f, 60.f)), 60.f), EAshenSpell::ShotBurst, 0.f, 0.f, nullptr, &Colour);
				AAshenSparks::Play(GetWorld(), World(At + Way * Reach, 25.f), EAshenSpell::Nova, 330.f, 0.f, nullptr, &Colour);
			}
			UntilPuff = .16f;
		}
		else if (K == TEXT("snapbreath") && SnapFor > 0.f && SnapFor < .72f)
		{
			const FVector2D Way(FMath::Cos(BreathAt), FMath::Sin(BreathAt));
			for (const float Reach : { 300.f, 480.f, 660.f, 820.f })
			{
				AAshenSparks::Line(GetWorld(), Body->Tip(TEXT("jaw")), World(At + Way * Reach, 40.f), Colour);
				AAshenSparks::Play(GetWorld(), World(At + Way * (Reach + FMath::FRandRange(-60.f, 60.f)), 50.f), EAshenSpell::Nova, 320.f, 0.f, nullptr, &Colour);
			}
			UntilPuff = .15f;
		}
		else if (K == TEXT("skybreath") && DashFor >= 0.f)
		{
			// Down from between her jaws to the ground under and a little ahead of her.
			const FVector2D Way = (DashTo - DashFrom).GetSafeNormal();
			for (const float Ahead : { 60.f, 190.f, 320.f })
			{
				AAshenSparks::Line(GetWorld(), Body->Tip(TEXT("jaw")), World(At + Way * Ahead, 30.f), Colour);
				AAshenSparks::Play(GetWorld(), World(At + Way * Ahead, 40.f), EAshenSpell::Nova, 340.f, 0.f, nullptr, &Colour);
			}
			UntilPuff = .10f;
		}
		else if (P.Dig > .5f)
		{
			// The ridge it pushes up as it hunts.
			AAshenSparks::Play(GetWorld(), World(At, 20.f), EAshenSpell::Nova, 260.f, 0.f, nullptr, &Colour);
			UntilPuff = .22f;
		}
		else if (Push > 0.f || Pull > 0.f)
		{
			AAshenSparks::Play(GetWorld(), World(At, 60.f), EAshenSpell::Nova, 1500.f, 0.f, nullptr, &Colour);
			UntilPuff = .45f;
		}
		else if (K == TEXT("beam"))
		{
			const int32 Arms = Phase >= 3 ? 3 : 2;
			for (int32 I = 0; I < Arms; ++I)
			{
				const double Angle = BeamAt + I * UE_DOUBLE_TWO_PI / Arms;
				const FVector2D Way(FMath::Cos(Angle), FMath::Sin(Angle));
				Beam(World(At + Way * 70.0, Height() + 420.f), World(At + Way * 660.0, 30.f), CastFor > 1.2f ? 58.f : 16.f, CastFor > 1.2f ? .26f : .45f);
				if (CastFor > 1.2f)
				{
					Burst(At + Way * FMath::FRandRange(220.f, 640.f), 42.f, .5f);
				}
			}
			UntilPuff = CastFor > 1.2f ? .16f : .4f;
		}
	}
	// Light goes up from every place that will save them.
	UntilSign -= DeltaSeconds;
	if (UntilSign <= 0.f && Safe.Num() && !bOver)
	{
		UntilSign = .45f;
		const FAshenLook Holy = FAshenLook::Of(TEXT("Holy"));
		const bool bLee = K == TEXT("menhirs") || K == TEXT("deepfreeze");
		for (const FSafe& Each : Safe)
		{
			const FVector2D Place = bLee ? Each.At + (Each.At - At).GetSafeNormal() * 80.0 : Each.At;
			AAshenSparks::Play(GetWorld(), World(Place, 20.f), EAshenSpell::Rise, (bLee ? 45.f : Each.Radius * .8f) * Px, .6f, nullptr, &Holy);
		}
	}
	// What is coming down out of the sky.
	for (const FProp& Each : Falling)
	{
		if (!Each.Mesh.IsValid())
		{
			continue;
		}
		float High = 0.f;
		if (Each.Kind == 3)
		{
			const float V = FMath::Clamp((T - .72f) / .28f, 0.f, 1.f);
			High = T < .72f ? 6000.f : (1.f - V) * 760.f * Px - 130.f;
			Each.Mesh->SetVisibility(T >= .72f);
		}
		else
		{
			const float U = FMath::Min(1.f, CastFor / (Each.Kind == 2 ? 1.6f : 1.7f));
			High = (1.f - U * U) * 640.f * Px - 14.f;
		}
		Each.Mesh->SetWorldLocation(World(Each.At, High));
	}
}

void AAshenRaid::DrawZones()
{
	Danger->Wipe();
	Haven->Wipe();
	auto Lay = [this](UAshenField* On, const FVector2D& Place, float Radius, float Done, float)
	{
		On->Lay(World(Place, 0.f), Radius * Px, Done);
	};
	for (int32 Index = 0; Index < Zones.Num() && !bOver; ++Index)
	{
		const FZone& Each = Zones[Index];
		Lay(Danger, Each.At, Each.Radius, 1.f - Each.Left / FMath::Max(Each.Total, .01f), 3.f + (Index % 7) * .35f);
	}
	for (int32 Index = 0; Index < Pools.Num() && !bOver; ++Index)
	{
		Lay(Danger, Pools[Index].At, Pools[Index].Radius, .55f, 2.4f);
	}
	if (Casting == TEXT("beam") && !bOver)
	{
		const int32 Arms = Phase >= 3 ? 3 : 2;
		for (int32 K = 0; K < Arms; ++K)
		{
			const double Angle = BeamAt + K * UE_DOUBLE_TWO_PI / Arms;
			for (float R = 90.f; R < 680.f; R += 15.f)
			{
				Lay(Danger, At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * R, 27.f, CastFor < 1.2f ? CastFor / 2.4f : 1.f, 5.f);
			}
		}
	}
	if (Casting == TEXT("doors") && !bOver)
	{
		// The one quarter that is spared, and the rest.
		const float Round = FMath::Frac((CastFor) / 2.7f);
		for (float R = 60.f; R < 660.f; R += 46.f)
		{
			const int32 Around = FMath::RoundToInt(R * UE_TWO_PI / 60.f);
			for (int32 I = 0; I < Around; ++I)
			{
				const float Angle = I * UE_TWO_PI / Around;
				const bool bSpared = FMath::Abs(FMath::FindDeltaAngleRadians(Angle, Door)) < .52f;
				Lay(bSpared ? Haven : Danger, At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * R, bSpared ? 44.f : 57.f, bSpared ? .8f : Round, bSpared ? 6.f : 4.f);
			}
		}
	}
	for (const FSeed& Each : Seeds)
	{
		if (!Each.bOut && !bOver)
		{
			Lay(Haven, Each.At, 40.f + 5.f * FMath::Sin(CastFor * 7.f), CastFor / FMath::Max(CastTime, .01f), 6.f);
		}
	}
	for (const FWell& Each : Wells)
	{
		if (Each.Back <= 0.f && !bOver)
		{
			Lay(Haven, Each.At, Each.Radius, .35f, 5.5f);
		}
	}
	const bool bLee = Casting == TEXT("menhirs") || Casting == TEXT("deepfreeze");
	for (const FSafe& Each : Safe)
	{
		if (!bLee)
		{
			Lay(Haven, Each.At, Each.Radius, CastFor / CastTime, 6.f);
			continue;
		}
		// The lee behind each stone, once it has landed.
		const FVector2D Way = (Each.At - At).GetSafeNormal();
		for (int32 J = 1; J < 5 && CastFor > 1.7f; ++J)
		{
			Lay(Haven, Each.At + Way * (J * 42.0), Each.Radius * .8f, 1.f - J * .2f, 6.f + J * .3f);
		}
	}
	if (Casting == TEXT("doors"))
	{
		Danger->Spare(*Haven);
	}
	Danger->Show();
	Haven->Show();
}

// ---- the law of the field, and the moves of the later faces

float AAshenRaid::Height() const
{
	// A pass comes down almost to the heads of those below, and goes up again at the end of it.
	return Aloft * FMath::Lerp(620.f, 250.f, Stoop);
}

bool AAshenRaid::InTheAir() const
{
	return (Casting == TEXT("flight") || Casting == TEXT("skybreath")) && CastFor < CastTime - 1.3f;
}

void AAshenRaid::Quake(const FVector& Where, float Hard) const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Near = Hero ? FMath::Clamp(1.f - FVector::Dist2D(Where, Hero->GetActorLocation()) / 1900.f, 0.f, 1.f) : 0.f;
	if (UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr; Kit && Near > 0.f)
	{
		Kit->Shake(Hard * Near);
	}
}

void AAshenRaid::Lights(int32 Count, float Radius, float Fuel)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Angle = Index * UE_DOUBLE_TWO_PI / Count + .6;
		Wells.Add({ Within(FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 330.0, 100), FVector2D(-FMath::Sin(Angle), FMath::Cos(Angle)), Radius, Fuel, 0.f });
	}
}

void AAshenRaid::Rule(float DeltaSeconds)
{
	ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Hero || !Face)
	{
		return;
	}
	const FVector2D Stands = HeroAt();
	const float Stride = FMath::Max(Hero->GetCharacterMovement()->MaxWalkSpeed, 300.f);
	const FAshenLook Colour = Hue();
	// Ground that goes on burning.
	bool bIn = false;
	for (int32 Index = Pools.Num() - 1; Index >= 0; --Index)
	{
		Pools[Index].Left -= DeltaSeconds;
		bIn |= FVector2D::Distance(Pools[Index].At, Stands) < Pools[Index].Radius;
		if (Pools[Index].Left <= 0.f)
		{
			Pools.RemoveAtSwap(Index);
		}
	}
	UntilSparks -= DeltaSeconds;
	if (bIn && UntilSparks <= 0.f)
	{
		UntilSparks = .6f;
		Share(.05f * Power);
	}
	UntilLaw -= DeltaSeconds;
	switch (Face->Law)
	{
	case EAshenLaw::Strikes:
		if (UntilLaw <= 0.f && Down <= 0.f)
		{
			UntilLaw = 3.1f - .3f * Phase;
			Zone(Stands + FVector2D(FMath::FRandRange(-16.f, 16.f), FMath::FRandRange(-16.f, 16.f)), 1.f, 44, 1.15f);
		}
		break;
	case EAshenLaw::Barrow:
		if (UntilLaw <= 0.f)
		{
			UntilLaw = 20.f - 1.5f * Phase;
			if (Living(1) < 4)
			{
				CallYoung(1, 1 + (Phase > 1 ? 1 : 0), 280);
			}
		}
		break;
	case EAshenLaw::Undertow:
	{
		// Toward the middle of the field, wherever she is.
		const double Out = Stands.Size();
		if (Out > 60.0)
		{
			Hero->AddActorWorldOffset(FVector(-Stands / Out, 0.0) * Stride * .17f * DeltaSeconds, true);
		}
		if (Out < 95.0 && UntilBite <= 0.f && Casting != TEXT("beam"))
		{
			UntilBite = .7f;
			Share(.06f * Power);
		}
		UntilBite -= DeltaSeconds;
		if (UntilLaw <= 0.f)
		{
			UntilLaw = 1.5f;
			FAshenLook Swirl = Colour;
			Swirl.Skill = NAME_None;
			AAshenSparks::Play(GetWorld(), World(FVector2D::ZeroVector, 14.f), EAshenSpell::Field, 330.f, 1.8f, nullptr, &Swirl);
		}
		break;
	}
	case EAshenLaw::Gale:
	{
		WindFor -= DeltaSeconds;
		if (WindFor <= 0.f)
		{
			WindFor = 9.f;
			WindWay += FMath::FRandRange(1.3f, 3.2f);
			Tell(TEXT("The wind turns"), 1.6f);
		}
		const FVector Way(FMath::Cos(WindWay), FMath::Sin(WindWay), 0.0);
		Hero->AddActorWorldOffset(Way * Stride * .2f * DeltaSeconds, true);
		if (UntilLaw <= 0.f)
		{
			UntilLaw = .35f;
			const FAshenLook Wind = FAshenLook::Of(TEXT("Wind"));
			const FVector From = Hero->GetActorLocation() - Way * 420.0 + FVector(-Way.Y, Way.X, 0.0) * FMath::FRandRange(-420.f, 420.f) + FVector(0.0, 0.0, FMath::FRandRange(-40.f, 160.f));
			AAshenSparks::Line(GetWorld(), From, From + Way * 620.0, Wind);
		}
		break;
	}
	case EAshenLaw::Dark:
	case EAshenLaw::Miasma:
	case EAshenLaw::Cold:
	{
		const bool bDark = Face->Law == EAshenLaw::Dark, bLily = Face->Law == EAshenLaw::Miasma;
		if (Wells.IsEmpty())
		{
			Lights(3, bDark ? 98.f : bLily ? 74.f : 82.f, bLily ? 3.4f : 8.f);
		}
		bool bEased = false;
		for (FWell& Each : Wells)
		{
			if (Each.Back > 0.f)
			{
				Each.Back -= DeltaSeconds;
				if (Each.Back <= 0.f)
				{
					Each.At = Within(FVector2D(FMath::FRandRange(-420.f, 420.f), FMath::FRandRange(-380.f, 380.f)), 100);
					Each.Fuel = bLily ? 3.4f : 8.f;
				}
				continue;
			}
			const bool bHere = FVector2D::Distance(Each.At, Stands) < Each.Radius + 4.0;
			bEased |= bHere;
			if (bDark)
			{
				// The light wanders, and never into the corner.
				Each.At += Each.Way * 26.0 * DeltaSeconds;
				if (FVector2D::Distance(Each.At, Within(Each.At, 120)) > 1.0 || FMath::FRand() < DeltaSeconds * .12f)
				{
					Each.Way = (-Each.At).GetSafeNormal().GetRotated(FMath::FRandRange(-80.f, 80.f));
				}
			}
			else if (bHere)
			{
				Each.Fuel -= DeltaSeconds;
				if (Each.Fuel <= 0.f)
				{
					Each.Back = bLily ? 6.f : 10.f;
					Tell(bLily ? TEXT("The lilies wilt") : TEXT("The hearth burns out"), 1.6f);
				}
			}
		}
		Burden = FMath::Clamp(Burden + (bEased ? -DeltaSeconds / 1.6f : DeltaSeconds / (15.f - 1.2f * Phase)), 0.f, 1.f);
		if (Burden >= 1.f && UntilLaw <= 0.f)
		{
			UntilLaw = .5f;
			Share(.055f * Power);
		}
		UntilSign -= bDark ? 0.f : 0.f;
		if (UntilPuff <= 0.f)
		{
			const FAshenLook Kind = FAshenLook::Of(bDark ? TEXT("Holy") : bLily ? TEXT("Nature") : TEXT("Fire"));
			for (const FWell& Each : Wells)
			{
				if (Each.Back <= 0.f && FMath::FRand() < .22f)
				{
					AAshenSparks::Play(GetWorld(), World(Each.At, 80.f), EAshenSpell::Rise, Each.Radius * .6f * Px, .8f, nullptr, &Kind);
				}
			}
		}
		break;
	}
	default:
		break;
	}
}

void AAshenRaid::Echo(float Seconds)
{
	ShadesFor = Seconds;
	const FVector2D Off = (At - HeroAt()).GetSafeNormal();
	ShadeAt = { Within(HeroAt() + Off.GetRotated(118.f) * 300.0, 60), Within(HeroAt() + Off.GetRotated(-118.f) * 300.0, 60) };
	while (Shades.Num() < 2)
	{
		USceneComponent* Stands = NewObject<USceneComponent>(this);
		Stands->SetupAttachment(RootComponent);
		Stands->RegisterComponent();
		UAshenRaidBody* Shade = NewObject<UAshenRaidBody>(this);
		Shade->RegisterComponent();
		Shade->Wear(Stands, Def->Key, Def->Scale * .92f, 0.f, false, Tier);
		Shade->Steep((Shade->HasOwnFace() ? FLinearColor::White : Face->Dye) * .3f);
		ShadeFrames.Add(Stands);
		Shades.Add(Shade);
	}
	for (const FVector2D& Each : ShadeAt)
	{
		Boom(Each, 120);
	}
}

void AAshenRaid::Beat(FAshenRaidPose& P) const
{
	// When each cast's blows land, so that the arm comes down as the ground goes.
	struct FHits { FName Move; float First, Every; int32 Count, Style; bool bTurns; };
	static const FHits All[] = { { TEXT("cleave"), 1.35f, 9.f, 1, 1, false }, { TEXT("slams"), .95f, .75f, 6, 0, true }, { TEXT("rings"), 1.6f, 1.35f, 2, 2, false }, { TEXT("menhirs"), .75f, 9.f, 1, 3, false }, { TEXT("tower"), 4.9f, 9.f, 1, 3, false }, { TEXT("deepfreeze"), .75f, 9.f, 1, 2, false },
		{ TEXT("landslide"), .55f, 1.35f, 4, 2, false }, { TEXT("blacktide"), .55f, 1.9f, 4, 2, false }, { TEXT("glass"), 1.9f, 2.1f, 4, 2, false }, { TEXT("tongue"), 1.25f, .85f, 6, 1, true }, { TEXT("watch"), .9f, 9.f, 1, 2, false }, { TEXT("brood"), .9f, 9.f, 1, 2, false }, { TEXT("clutch"), .9f, 9.f, 1, 2, false },
		{ TEXT("lanes"), 1.35f, 1.5f, 5, 0, true }, { TEXT("seeds"), .75f, 9.f, 1, 3, false }, { TEXT("doors"), 2.7f, 2.7f, 3, 2, false }, { TEXT("kings"), 1.1f, 9.f, 1, 2, false }, { TEXT("mirror"), 1.5f, 9.f, 1, 1, false }, { TEXT("flight"), 1.f, 99.f, 0, 2, false } };
	const FHits* Mine = Algo::FindByPredicate(All, [this](const FHits& Each) { return Each.Move == Casting; });
	if (!Mine)
	{
		return;
	}
	const float Takes = FMath::Min(1.5f, Mine->Every * 1.3f);
	for (int32 K = 0; K < Mine->Count; ++K)
	{
		const float Strikes = Mine->First + K * Mine->Every, Share = .55f + (CastFor - Strikes) / Takes;
		if (Share > 0.f && Share < 1.f && Strikes < CastTime + .3f && (K + 1 >= Mine->Count || Share < .55f + (Mine->Every * .42f) / Takes))
		{
			P.Attack = Share;
			P.Style = Mine->Style;
			P.Side = Mine->bTurns ? (K % 2 ? 1.f : -1.f) : (Blows % 2 ? -1.f : 1.f);
			break;
		}
	}
}

// ---- how it ends

void AAshenRaid::Lost()
{
	bLost = true;
	bOver = true;
	OverFor = 0.f;
	const double Left = AshenCombat::GetNumber(Boss, TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0), 1.0);
	Clear();
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->ShowCard(TEXT("The raid has fallen"), FString::Printf(TEXT("%s stands at %d%%"), Def->Name, FMath::Max(1, FMath::RoundToInt32(Left * 100.0))));
	}
}

void AAshenRaid::Won()
{
	bOver = true;
	OverFor = 0.f;
	Clear();
	Down = 0.f;
	for (const FYoung& Each : Young)
	{
		if (AshenCombat::IsAlive(Each.Who.Get()))
		{
			UGameplayStatics::ApplyDamage(Each.Who.Get(), 1000000.f, nullptr, this, nullptr);
		}
	}
	for (int32 K = 0; K < 5; ++K)
	{
		Boom(At + FVector2D(FMath::FRandRange(-110.f, 110.f), FMath::FRandRange(-90.f, 90.f)), 60.f + K * 45.f);
	}
	AshenVoice::Play(this, TEXT("master"));
	UAshenGame* Game = UAshenGame::Get(this);
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const FString Said = Game ? Game->RaidSpoils(Def->Key, Tier, FloorNumber) : FString();
	if (UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->ShowCard(FString(Def->Name) + TEXT(" ") + Def->Falls, bScouting ? FString(TEXT("you have scouted ")) + Def->Scouted : FString(TEXT("victory: ")) + FAshenRaidTier::Rank(Tier));
		Kit->Tell(Said, 14.f);
	}
	// The way home opens where they came in.
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Town/M_TownPortal.M_TownPortal"));
	WayHome = NewObject<UStaticMeshComponent>(this);
	WayHome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	WayHome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WayHome->SetCastShadow(false);
	WayHome->SetupAttachment(RootComponent);
	WayHome->RegisterComponent();
	WayHome->SetWorldLocationAndRotation(World(FVector2D(-FieldX * .9, 0.0), 230.f), FRotator(0.f, 90.f, 90.f));
	WayHome->SetWorldScale3D(FVector(4.2f, 4.2f, 1.f));
	if (Paint)
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Paint, WayHome);
		const FLinearColor Colour = Hex(Face->Colour);
		Own->SetVectorParameterValue(TEXT("ColA"), Colour);
		Own->SetVectorParameterValue(TEXT("ColB"), Colour * 0.15f);
		Own->SetVectorParameterValue(TEXT("ColC"), FMath::Lerp(Colour, FLinearColor::White, 0.6f));
		WayHome->SetMaterial(0, Own);
	}
}

FString AAshenRaid::Prompt(const FVector& Place) const
{
	if (!Def || !bPlaced)
	{
		return FString();
	}
	const bool bAtDoor = FVector2D::Distance(Local(Place), FVector2D(-FieldX * .9, 0.0)) < 90.0;
	return bOver ? (!bLost ? FString(TEXT("Return to town")) : FString()) : bAtDoor ? FString(TEXT("Leave the raid")) : FString();
}

void AAshenRaid::Use(const FVector& Place)
{
	if (!Prompt(Place).IsEmpty())
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true);
	}
}

FString AAshenRaid::Title() const
{
	return Def ? FString(Def->Where) + TEXT(" - ") + FAshenRaidTier::Rank(Tier) : FString();
}

TSharedPtr<FAshenChart> AAshenRaid::Chart() const
{
	auto Out = [this](const FVector2D& Place) { return FVector2D(Middle) + Place * Px; };
	if (!Drawn_)
	{
		Drawn_ = MakeShared<FAshenChart>();
		constexpr int32 Wide = 44;
		const double Cell = FMath::Max(FieldX, FieldY) * Px * 2.2 / Wide;
		Drawn_->Lay(Wide, Wide, Cell, FVector2D(Middle) - FVector2D(Wide * Cell * 0.5), FMath::Lerp(Hex(Def->Colour) * 0.2f, FLinearColor(0.17f, 0.145f, 0.11f), 0.6f), FLinearColor(0.02f, 0.1f, 0.18f));
		for (int32 Index = 0; Index < Wide * Wide; ++Index)
		{
			const double X = (Index / Wide + 0.5 - Wide * 0.5) * Cell / Px, Y = (Index % Wide + 0.5 - Wide * 0.5) * Cell / Px;
			if (FMath::Square(X / FieldX) + FMath::Square(Y / FieldY) <= 1.0)
			{
				Drawn_->Cells[Index] = FAshenChart::ECell::Ground;
			}
		}
		for (int32 Index = 0; Index < Wide * Wide; ++Index)
		{
			Drawn_->Reveal(Index);
		}
		Drawn_->Refresh();
	}
	using M = FAshenChart::EMark;
	TArray<FAshenChart::FMark>& Marks = Drawn_->Marks;
	Marks.Reset();
	for (const FSafe& Each : Safe)
	{
		Marks.Add({ Out(Each.At), M::Safe, TEXT("Safe") });
	}
	for (const FWell& Each : Wells)
	{
		if (Each.Back <= 0.f)
		{
			Marks.Add({ Out(Each.At), M::Spot, FString() });
		}
	}
	for (const FSeed& Each : Seeds)
	{
		if (!Each.bOut)
		{
			Marks.Add({ Out(Each.At), M::Spot, FString() });
		}
	}
	for (const FYoung& Each : Young)
	{
		if (AshenCombat::IsAlive(Each.Who.Get()))
		{
			Marks.Add({ FVector2D(Each.Who->GetActorLocation()), M::Foe, FString() });
		}
	}
	Marks.Add({ Out(FVector2D(-FieldX * .9, 0.0)), M::Start, TEXT("Way home") });
	if (!bOver)
	{
		Marks.Add({ Out(At), M::Boss, FString() });
	}
	return Drawn_;
}

FAshenBossView AAshenRaid::View() const
{
	FAshenBossView Out;
	Out.bOn = IsFighting() && Boss;
	if (!Out.bOn)
	{
		return Out;
	}
	Out.Name = FString(Def->Name) + TEXT(", ") + Face->Title;
	Out.Colour = Hex(Face->Colour);
	if (Face->Law == EAshenLaw::Dark || Face->Law == EAshenLaw::Miasma || Face->Law == EAshenLaw::Cold)
	{
		Out.Burden = Burden;
		Out.BurdenName = Face->Law == EAshenLaw::Dark ? TEXT("The dark: stay in the light") : Face->Law == EAshenLaw::Miasma ? TEXT("Miasma: breathe among the lilies") : TEXT("Cold: warm yourself at a hearth");
	}
	Out.Health = AshenCombat::GetNumber(Boss, TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0), 1.0);
	Out.Stagger = Reeling / 100.f;
	Out.Phase = Phase + 1;
	Out.bDown = Down > 0.f;
	Out.bBerserk = bBerserk;
	if (const FMoveWords* Words = WordsOf(Casting))
	{
		Out.Cast = Words->Name;
		Out.Tip = Words->Tip;
		Out.bAnswer = Words->bAnswer;
		Out.CastShare = FMath::Clamp(CastFor / CastTime, 0.f, 1.f);
		Out.Broken = Casting == TEXT("doom") ? Broken : -1.f;
	}
	return Out;
}
