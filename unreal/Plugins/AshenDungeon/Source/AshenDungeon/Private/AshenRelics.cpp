#include "AshenRelics.h"

#include "GameFramework/Pawn.h"

#include "AshenCombat.h"
#include "AshenKitComponent.h"
#include "AshenVoice.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Centimetres: how high the ring's middle stands, how wide the way through is, and the height of the dais. */
	constexpr float EyeUp = 248.f, RingWide = 210.f, DaisUp = 45.f;
	/** And the crystal's height over the shrine's floor. */
	constexpr float HangsAt = 222.f;

	UStaticMesh* Relic(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Relics/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UMaterialInstanceDynamic* Skin(const TCHAR* Name, UObject* Outer)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Materials/%s.%s"), Name, Name));
		return Base ? UMaterialInstanceDynamic::Create(Base, Outer) : nullptr;
	}

	template <typename T>
	T* Fix(USceneComponent* To, const FTransform& At)
	{
		T* Made = NewObject<T>(To->GetOwner());
		Made->CreationMethod = To->CreationMethod;
		Made->SetupAttachment(To);
		Made->SetRelativeTransform(At);
		return Made;
	}

	UStaticMeshComponent* Piece(USceneComponent* To, UStaticMesh* Mesh, UMaterialInterface* Paint, const FTransform& At, bool bSolid, bool bShadow)
	{
		if (!Mesh)
		{
			return nullptr;
		}
		UStaticMeshComponent* Made = Fix<UStaticMeshComponent>(To, At);
		Made->SetStaticMesh(Mesh);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		// Nothing here comes between the hero and the camera.
		Made->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(bShadow);
		if (Paint)
		{
			Made->SetMaterial(0, Paint);
		}
		Made->RegisterComponent();
		return Made;
	}

	UPointLightComponent* Light(USceneComponent* To, const FVector& At, const FLinearColor& Colour, float Strength, float Far)
	{
		UPointLightComponent* Made = Fix<UPointLightComponent>(To, FTransform(At));
		Made->SetMobility(EComponentMobility::Movable);
		Made->IntensityUnits = ELightUnits::Candelas;
		Made->Intensity = Strength;
		Made->AttenuationRadius = Far;
		Made->LightColor = Colour.ToFColor(true);
		Made->SourceRadius = 24.f;
		Made->CastShadows = false;
		Made->RegisterComponent();
		return Made;
	}

	UInstancedStaticMeshComponent* Sparks(USceneComponent* To, const FLinearColor& Colour, float Power, int32 Count)
	{
		UInstancedStaticMeshComponent* Made = Fix<UInstancedStaticMeshComponent>(To, FTransform::Identity);
		Made->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		Made->bAffectDynamicIndirectLighting = false;
		if (UMaterialInstanceDynamic* Glow = Skin(TEXT("M_AshenGlow"), Made))
		{
			Glow->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour);
			Glow->SetVectorParameterValue(TEXT("EmissiveFactor"), FMath::Lerp(Colour, FLinearColor::White, 0.25f));
			Glow->SetScalarParameterValue(TEXT("Power"), Power);
			Made->SetMaterial(0, Glow);
		}
		Made->RegisterComponent();
		TArray<FTransform> None;
		None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Count);
		Made->AddInstances(None, false, false);
		return Made;
	}

	FLinearColor Pure(const FLinearColor& Colour)
	{
		return Colour / FMath::Max(Colour.GetMax(), 0.05f);
	}

	UMaterialInstanceDynamic* RelicSkin(UObject* Outer, const FAshenRelicLook& Look, bool bLoose)
	{
		UMaterialInstanceDynamic* Own = Skin(TEXT("M_Relic"), Outer);
		if (Own)
		{
			const FLinearColor Lit = Pure(Look.Light);
			Own->SetVectorParameterValue(TEXT("Tint"), Look.Stone);
			Own->SetVectorParameterValue(TEXT("Rune"), Lit);
			Own->SetVectorParameterValue(TEXT("Gem"), Lit);
			Own->SetScalarParameterValue(TEXT("Moss"), Look.Moss);
			Own->SetScalarParameterValue(TEXT("Loose"), bLoose ? 1.f : 0.f);
		}
		return Own;
	}

	const UWorld* PlayingIn(const USceneComponent* What)
	{
		const UWorld* World = What->GetWorld();
		return World && World->IsGameWorld() ? World : nullptr;
	}
}

// ---- the portal

UAshenPortal::UAshenPortal()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UAshenPortal* UAshenPortal::Raise(AActor* Owner, const FTransform& At, const FAshenRelicLook& Look, bool bOpen, bool bGuarded)
{
	UAshenPortal* Made = NewObject<UAshenPortal>(Owner);
	Made->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Made->SetupAttachment(Owner->GetRootComponent());
	Made->RegisterComponent();
	Made->SetWorldTransform(At);
	Made->bIsOpen = bOpen;
	Made->Open = bOpen ? 1.f : 0.f;
	Made->Awake = bOpen ? 1.f : 0.12f;
	Made->Build(Look, bGuarded);
	return Made;
}

FVector UAshenPortal::Heart() const
{
	return GetComponentTransform().TransformPosition(FVector(0.0, 0.0, EyeUp));
}

void UAshenPortal::Clear()
{
	for (USceneComponent* Part : Parts)
	{
		if (IsValid(Part))
		{
			Part->DestroyComponent();
		}
	}
	Parts.Reset();
}

void UAshenPortal::Build(const FAshenRelicLook& Look, bool bGuarded)
{
	const float Big = GetComponentScale().X;
	UMaterialInstanceDynamic* Stone = RelicSkin(this, Look, false);
	Skins.Add(Stone);
	Parts.Add(Piece(this, Relic(TEXT("portal_dais")), Stone, FTransform::Identity, true, true));
	Parts.Add(Piece(this, Relic(TEXT("portal_ring")), Stone, FTransform::Identity, true, true));
	if (bGuarded)
	{
		Parts.Add(Piece(this, Relic(TEXT("portal_guard")), Stone, FTransform::Identity, true, true));
	}
	// The swirl stands across the way, its face to those who come.
	Swirl = Skin(TEXT("M_PortalSwirl"), this);
	if (Swirl)
	{
		const FLinearColor Lit = Pure(Look.Light);
		Swirl->SetVectorParameterValue(TEXT("ColA"), Lit);
		Swirl->SetVectorParameterValue(TEXT("ColB"), Look.Deep);
		Swirl->SetScalarParameterValue(TEXT("Radius"), RingWide * Big);
		Swirl->SetScalarParameterValue(TEXT("Open"), Open);
		Swirl->SetScalarParameterValue(TEXT("Seed"), FMath::Frac(GetComponentLocation().X * 0.00137) * 40.f);
	}
	Sheet = Piece(this, LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")), Swirl, FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.0, 0.0, EyeUp), FVector(RingWide * 2.7f / 100.f)), false, false);
	Parts.Add(Sheet);
	if (Sheet)
	{
		Sheet->SetVisibility(Open > 0.f);
	}

	// Splinters that never fell, and the stones the pylons' claws hold.
	UMaterialInstanceDynamic* Loose = RelicSkin(this, Look, true);
	Skins.Add(Loose);
	for (int32 Index = 0; Index < 9; ++Index)
	{
		const TCHAR* Names[] = { TEXT("portal_shard0"), TEXT("portal_shard1"), TEXT("portal_shard2") };
		UStaticMeshComponent* Shard = Piece(this, Relic(Names[Index % 3]), Loose, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.75f + 0.09f * (Index * 7 % 5))), false, true);
		Floating.Add(Shard);
		Parts.Add(Shard);
	}
	if (bGuarded)
	{
		for (const float Side : { -1.f, 1.f })
		{
			UStaticMeshComponent* Stone_ = Piece(this, Relic(TEXT("portal_crystal")), Loose, FTransform(FVector(0.0, Side * 370.0, 560.0)), false, false);
			Floating.Add(Stone_);
			Parts.Add(Stone_);
			Lamps.Add(Light(this, FVector(-30.0, Side * 370.0, 575.0), Pure(Look.Light), 16.f, 700.f));
		}
		if (Look.bFlames)
		{
			UInstancedStaticMeshComponent* Fire = Fix<UInstancedStaticMeshComponent>(this, FTransform::Identity);
			Fire->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
			Fire->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Fire->SetCanEverAffectNavigation(false);
			Fire->SetCastShadow(false);
			Fire->SetMaterial(0, Skin(TEXT("M_RelicFlame"), Fire));
			Fire->RegisterComponent();
			for (const float Fore : { -1.f, 1.f })
			{
				for (const float Side : { -1.f, 1.f })
				{
					const FVector Bowl(Fore * 225.0, Side * 270.0, 30.0 + 98.0);
					for (int32 Card = 0; Card < 3; ++Card)
					{
						// Each card stands up on its foot, turned a third of the way round from the last.
						const FQuat Up = FRotator(0.f, Card * 60.f + 15.f, 0.f).Quaternion() * FRotator(0.f, 0.f, 90.f).Quaternion();
						Fire->AddInstance(FTransform(Up, Bowl + FVector(0.0, 0.0, 47.0), FVector(0.78, 1.05, 1.0)), false);
					}
					if (Fore < 0.f || Big > 0.85f)
					{
						Lamps.Add(Light(this, Bowl + FVector(0.0, 0.0, 70.0), FLinearColor(1.f, 0.42f, 0.13f), 30.f, 850.f));
					}
				}
			}
			Parts.Add(Fire);
		}
	}
	// Its own light, thrown both ways.
	Lamps.Insert(Light(this, FVector(-130.0, 0.0, EyeUp), Pure(Look.Light), 0.f, 1500.f), 0);
	Lamps.Insert(Light(this, FVector(130.0, 0.0, EyeUp), Pure(Look.Light), 0.f, 1100.f), 1);
	Lamps[0]->SetSourceRadius(120.f);
	Lamps[1]->SetSourceRadius(120.f);
	for (UPointLightComponent* Each : Lamps)
	{
		Parts.Add(Each);
	}
	Motes = Sparks(this, Pure(Look.Light), 16.f, 110);
	Parts.Add(Motes);
	for (int32 Index = 0; Index < 110; ++Index)
	{
		Seeds.Add(FVector(FMath::FRand(), FMath::FRand(), FMath::FRand()));
	}
	TickComponent(0.f, LEVELTICK_All, nullptr);
}

void UAshenPortal::SetOpen(bool bOpen)
{
	if (bOpen && !bIsOpen)
	{
		Flash = 1.f;
		if (const UWorld* World = PlayingIn(this))
		{
			AshenVoice::Play(World, TEXT("gate"));
			AshenVoice::PlayAt(World, TEXT("boom"), Heart(), 0.6f);
		}
	}
	bIsOpen = bOpen;
}

void UAshenPortal::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (ThisTickFunction)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	}
	Time += DeltaTime;
	// The signs wake first, from the foot of the ring up; then the swirl tears open and overshoots a little.
	Awake = FMath::FInterpConstantTo(Awake, bIsOpen ? 1.f : 0.12f, DeltaTime, bIsOpen ? 0.75f : 0.4f);
	const float Wanted = bIsOpen && Awake > 0.7f ? 1.f : bIsOpen ? Open : 0.f;
	Open = FMath::FInterpConstantTo(Open, Wanted, DeltaTime, 1.15f);
	if (Open > 0.f)
	{
		Flash = FMath::Max(0.f, Flash - DeltaTime * 0.9f);
	}
	const float Swell = Open * (1.f + 0.13f * FMath::Sin(Open * UE_PI) * (Open < 1.f ? 1.f : 0.f));
	const float Breath = 0.92f + 0.08f * FMath::Sin(Time * 1.4f) + 0.04f * FMath::Sin(Time * 5.3f);
	for (UMaterialInstanceDynamic* Each : Skins)
	{
		if (Each)
		{
			Each->SetScalarParameterValue(TEXT("Live"), Awake);
			Each->SetScalarParameterValue(TEXT("GemPower"), FMath::Lerp(0.5f, 2.4f, Awake) * Breath);
		}
	}
	if (Swirl && Sheet)
	{
		Swirl->SetScalarParameterValue(TEXT("Open"), Swell);
		Swirl->SetScalarParameterValue(TEXT("Flash"), Open > 0.f ? Flash : 0.f);
		// Somebody standing right before it, the camera would be inside: from there the swirl is not drawn.
		bool bInside = false;
		if (const APlayerCameraManager* Eye = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
			const FVector To = Eye->GetCameraLocation() - GetComponentLocation();
			const FVector Us = Hero ? Hero->GetActorLocation() - GetComponentLocation() : FVector::ZeroVector;
			const double Ahead = FVector::DotProduct(To, GetForwardVector()), Mine = FVector::DotProduct(Us, GetForwardVector());
			bInside = To.Size() < 1100.0 && (FMath::Abs(Ahead) < 60.0 || (Hero && Ahead * Mine < 0.0));
		}
		if (Sheet->IsVisible() != (Open > 0.f && !bInside))
		{
			Sheet->SetVisibility(Open > 0.f && !bInside);
		}
	}
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		if (IsValid(Lamps[Index]))
		{
			const float Flicker = 0.88f + 0.08f * FMath::Sin(Time * 9.f + Index * 2.3f) + 0.06f * FMath::Sin(Time * 14.3f + Index * 4.1f);
			Lamps[Index]->SetIntensity(Index == 0 ? (40.f * Open + 260.f * Flash * (Open > 0.f ? 1.f : 0.f)) * Breath : Index == 1 ? 24.f * Open * Breath
				: Lamps[Index]->AttenuationRadius < 800.f ? 16.f * Awake : 30.f * Flicker);
		}
	}
	// Splinters ride round the ring; the crystals turn over their pylons.
	for (int32 Index = 0; Index < Floating.Num(); ++Index)
	{
		if (!IsValid(Floating[Index]))
		{
			continue;
		}
		if (Index >= 9)
		{
			const float Side = Index == 9 ? -1.f : 1.f;
			Floating[Index]->SetRelativeLocationAndRotation(FVector(0.0, Side * 370.0, 562.0 + 9.0 * FMath::Sin(Time * 1.1f + Side)), FRotator(6.f * FMath::Sin(Time * 0.7f), Time * 26.f * Side, 0.f));
			continue;
		}
		const float Way = Index % 2 ? 1.f : -1.f, Angle = Index * 0.698f + Way * 0.05f * Time + 0.4f, Out = 352.f + 26.f * FMath::Sin(Index * 2.1f) + 7.f * FMath::Sin(Time * 0.9f + Index);
		const FVector At(34.0 * FMath::Sin(Index * 3.7f + Time * 0.23f), FMath::Sin(Angle) * Out, EyeUp + FMath::Cos(Angle) * Out + 8.f * FMath::Sin(Time * 0.8f + Index * 1.7f));
		Floating[Index]->SetRelativeLocationAndRotation(At, FRotator(16.f * FMath::Sin(Time * 0.5f + Index), 14.f * FMath::Sin(Time * 0.37f + Index * 2.f), FMath::RadiansToDegrees(Angle) + 12.f * FMath::Sin(Time * 0.6f + Index)));
		// Those that would pass under the floor stay out of sight.
		Floating[Index]->SetVisibility(At.Z > DaisUp + 60.0);
	}
	// Motes are drawn in from all about, faster the nearer they come.
	if (Motes)
	{
		TArray<FTransform> Placed;
		Placed.Reserve(Seeds.Num());
		for (int32 Index = 0; Index < Seeds.Num(); ++Index)
		{
			const FVector& S = Seeds[Index];
			const float Life = 2.6f + 3.4f * S.X, F = FMath::Frac(Time / Life + S.Y), Near = FMath::Pow(1.f - F, 1.6f);
			const float Angle = S.Z * UE_TWO_PI + (1.f - Near) * 4.6f, Out = RingWide * (0.10f + 1.65f * Near), Fore = (S.X > 0.35f ? -1.f : 1.f) * (30.f + 250.f * Near * (0.3f + S.Y));
			const FVector At(Fore, FMath::Sin(Angle) * Out, FMath::Max(EyeUp + FMath::Cos(Angle) * Out, DaisUp + 6.0));
			const float Size = 0.028f * (0.5f + S.X) * FMath::Sin(F * UE_PI) * Open;
			Placed.Add(FTransform(FQuat::Identity, At, FVector(Size)));
		}
		Motes->BatchUpdateInstancesTransforms(0, Placed, false, true, true);
	}
}

// ---- the shrine

UAshenShrine::UAshenShrine()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UAshenShrine* UAshenShrine::Raise(AActor* Owner, const FTransform& At, const FAshenRelicLook& Look)
{
	UAshenShrine* Made = NewObject<UAshenShrine>(Owner);
	Made->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Made->SetupAttachment(Owner->GetRootComponent());
	Made->RegisterComponent();
	Made->SetWorldTransform(At);
	Made->Build(Look);
	return Made;
}

void UAshenShrine::Build(const FAshenRelicLook& Look)
{
	const FLinearColor Lit = Pure(Look.Light);
	UMaterialInstanceDynamic* Stone = RelicSkin(this, Look, false);
	UMaterialInstanceDynamic* Loose = RelicSkin(this, Look, true);
	Skins = { Stone, Loose };
	Parts.Add(Piece(this, Relic(TEXT("gazebo")), Stone, FTransform::Identity, true, true));
	Crystal = Piece(this, Relic(TEXT("crystal_heart")), Loose, FTransform(FVector(0.0, 0.0, HangsAt)), false, true);
	Parts.Add(Crystal);
	for (const TCHAR* Name : { TEXT("crystal_ring0"), TEXT("crystal_ring1") })
	{
		UStaticMeshComponent* Hoop = Piece(this, Relic(Name), Loose, FTransform(FVector(0.0, 0.0, HangsAt)), false, true);
		Hoops.Add(Hoop);
		Parts.Add(Hoop);
	}
	Beam = Skin(TEXT("M_SaveBeam"), this);
	Rings = Skin(TEXT("M_SaveWave"), this);
	for (UMaterialInstanceDynamic* Each : { Beam.Get(), Rings.Get() })
	{
		if (Each)
		{
			Each->SetVectorParameterValue(TEXT("Col"), Lit);
		}
	}
	UStaticMesh* Drum = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Parts.Add(Piece(this, Drum, Beam, FTransform(FQuat::Identity, FVector(0.0, 0.0, HangsAt + 1300.0), FVector(0.92, 0.92, 26.0)), false, false));
	Parts.Add(Piece(this, LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")), Rings, FTransform(FQuat::Identity, FVector(0.0, 0.0, 39.5), FVector(13.0)), false, false));
	Lamp = Light(this, FVector(0.0, 0.0, HangsAt + 6.0), Lit, 34.f, 1100.f);
	Lamp->SetSourceRadius(30.f);
	Parts.Add(Lamp);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const float Angle = (Index + 0.5f) * UE_HALF_PI + 0.39f;
		Parts.Add(Light(this, FVector(FMath::Cos(Angle) * 250.0, FMath::Sin(Angle) * 250.0, 285.0), FLinearColor(1.f, 0.56f, 0.22f), 11.f, 620.f));
	}
	Motes = Sparks(this, Lit, 14.f, 120);
	Parts.Add(Motes);
	for (int32 Index = 0; Index < 120; ++Index)
	{
		Seeds.Add(FVector(FMath::FRand(), FMath::FRand(), FMath::FRand()));
	}
	TickComponent(0.f, LEVELTICK_All, nullptr);
}

void UAshenShrine::Save(AActor* Hero)
{
	Since = 0.f;
	Keeper = Hero;
	if (const UWorld* World = PlayingIn(this))
	{
		AshenVoice::Play(World, TEXT("cast_Holy"), 0.8f);
		AshenVoice::Play(World, TEXT("level"), 0.55f);
	}
}

void UAshenShrine::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (ThisTickFunction)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	}
	Time += DeltaTime;
	if (Since >= 0.f)
	{
		Since += DeltaTime;
		Since = Since > Lasts ? -1.f : Since;
	}
	const bool bNow = Since >= 0.f;
	// Drawn up for half a second, let go all at once, and then a long fading.
	const float Draw = bNow ? FMath::SmoothStep(0.f, 0.5f, Since) * (1.f - FMath::SmoothStep(0.5f, 0.75f, Since)) : 0.f;
	const float Burst = bNow && Since > 0.45f ? FMath::Exp(-(Since - 0.45f) * 1.5f) : 0.f;
	const float Wave = bNow && Since > 0.45f ? (Since - 0.45f) * 330.f : 0.f;
	Turn += DeltaTime * (24.f + 620.f * Draw + 420.f * Burst);
	const float Pulse = 0.85f + 0.12f * FMath::Sin(Time * 1.6f) + 0.05f * FMath::Sin(Time * 4.1f);
	for (UMaterialInstanceDynamic* Each : Skins)
	{
		if (Each)
		{
			Each->SetScalarParameterValue(TEXT("GemPower"), 2.2f * Pulse + 5.f * Draw + 9.f * Burst);
			Each->SetScalarParameterValue(TEXT("Power"), 5.f * Pulse + 14.f * Burst);
			Each->SetScalarParameterValue(TEXT("Wave"), Wave);
		}
	}
	if (Beam)
	{
		Beam->SetScalarParameterValue(TEXT("Power"), 7.f * Burst * (bNow ? FMath::SmoothStep(0.45f, 0.6f, Since) : 0.f));
	}
	if (Rings)
	{
		Rings->SetScalarParameterValue(TEXT("Wave"), Wave);
		Rings->SetScalarParameterValue(TEXT("Power"), 5.f);
	}
	if (Lamp)
	{
		Lamp->SetIntensity(34.f * Pulse + 40.f * Draw + 320.f * Burst);
	}
	const float Lift = 6.f * FMath::Sin(Time * 1.2f) + 20.f * Draw + 26.f * Burst;
	if (Crystal)
	{
		Crystal->SetRelativeLocationAndRotation(FVector(0.0, 0.0, HangsAt + Lift), FRotator(0.f, Turn * 0.6f, 0.f));
		Crystal->SetRelativeScale3D(FVector(0.82f + 0.05f * Draw + 0.10f * Burst));
	}
	for (int32 Index = 0; Index < Hoops.Num(); ++Index)
	{
		if (IsValid(Hoops[Index]))
		{
			const float Way = Index ? -1.f : 1.f;
			const FQuat Tilt = FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn * 0.35f * Way)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Index ? 64.f : 28.f) + 0.12f * FMath::Sin(Time * 0.7f + Index)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn * Way));
			Hoops[Index]->SetRelativeLocationAndRotation(FVector(0.0, 0.0, HangsAt + Lift * 0.6f), Tilt);
			Hoops[Index]->SetRelativeScale3D(FVector(0.86f));
		}
	}
	if (Motes)
	{
		const FVector Hero = Keeper.IsValid() ? GetComponentTransform().InverseTransformPosition(Keeper->GetActorLocation()) : FVector(-160.0, 0.0, 130.0);
		TArray<FTransform> Placed;
		Placed.Reserve(Seeds.Num());
		for (int32 Index = 0; Index < Seeds.Num(); ++Index)
		{
			const FVector& S = Seeds[Index];
			// At rest a few rise slowly round the pedestal.
			const float F = FMath::Frac(Time * (0.09f + 0.07f * S.X) + S.Y), Angle = S.Z * UE_TWO_PI + Time * 0.35f + F * 2.5f, Out = 60.f + 110.f * S.X - 40.f * F;
			FVector At(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, 45.0 + 300.0 * F);
			float Size = Index % 3 == 0 ? 0.016f * (0.6f + S.X) * FMath::Sin(F * UE_PI) : 0.f;
			if (bNow && Since > 0.45f)
			{
				// Then all of them go from the crystal, round the hero and up.
				const float U = FMath::Clamp((Since - 0.45f - 0.7f * S.X) / 1.7f, 0.f, 1.f), Round = S.Z * UE_TWO_PI + U * 11.f;
				const FVector About = Hero + FVector(FMath::Cos(Round) * 62.0, FMath::Sin(Round) * 62.0, -85.0 + 215.0 * FMath::Max(0.f, U - 0.3f) / 0.7f);
				At = FMath::Lerp(FVector(0.0, 0.0, HangsAt + 10.0), About, FMath::SmoothStep(0.f, 0.42f, U));
				Size = 0.034f * (0.5f + S.Y) * FMath::Sin(U * UE_PI);
			}
			Placed.Add(FTransform(FQuat::Identity, At, FVector(Size)));
		}
		Motes->BatchUpdateInstancesTransforms(0, Placed, false, true, true);
	}
}

// ---- the healing fountain

namespace
{
	/** A.D's unit in centimetres, as the town is built. */
	constexpr double AdUnit = 4.4668;
	/** The strokes of the four signs that circle the water: life, tide, insight and clarity. */
	const TArray<TArray<FVector4f>>& Signs()
	{
		static const TArray<TArray<FVector4f>> All = {
		TArray<FVector4f>{ FVector4f(0.f, 4.f, 0.f, -4.f), FVector4f(-3.f, -2.f, 3.f, -2.f), FVector4f(-2.f, 1.f, 2.f, 1.f), FVector4f(-1.f, 3.f, 1.f, 3.f) },
		TArray<FVector4f>{ FVector4f(-3.f, -3.f, -1.f, -1.f), FVector4f(-1.f, -1.f, 1.f, -3.f), FVector4f(1.f, -3.f, 3.f, -1.f), FVector4f(-3.f, 1.f, -1.f, 3.f), FVector4f(-1.f, 3.f, 1.f, 1.f), FVector4f(1.f, 1.f, 3.f, 3.f) },
		TArray<FVector4f>{ FVector4f(0.f, -4.f, 3.f, 0.f), FVector4f(3.f, 0.f, 0.f, 4.f), FVector4f(0.f, 4.f, -3.f, 0.f), FVector4f(-3.f, 0.f, 0.f, -4.f), FVector4f(0.f, -1.f, 0.f, 1.f) },
		TArray<FVector4f>{ FVector4f(0.f, -4.f, 0.f, 0.f), FVector4f(-3.f, 0.f, 3.f, 0.f), FVector4f(3.f, 0.f, 0.f, 4.f), FVector4f(0.f, 4.f, -3.f, 0.f) },
		};
		return All;
	}
	const FLinearColor SignColours[] = { FLinearColor(0.25f, 1.f, 0.43f), FLinearColor(0.10f, 0.63f, 1.f), FLinearColor(0.10f, 0.26f, 1.f), FLinearColor(0.19f, 0.43f, 1.f) };

	/** From A.D's across, up and along to Unreal's axes. */
	FVector FromAd(double X, double Y, double Z)
	{
		return FVector(-Z, X, Y) * AdUnit;
	}
}

/** Threads of water, each a tube along a line, all in one sheet that is drawn anew every frame. */
struct UAshenFountain::FThreads
{
	static constexpr int32 Round = 7;
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<FVector2D> Uvs;
	TArray<FLinearColor> Colours;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Faces;

	void Add(const TArray<FVector>& Line, const TArray<double>& Wide, const FLinearColor& Colour)
	{
		const int32 First = Points.Num(), Count = Line.Num();
		FVector Side = FVector::UpVector;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Along = (Line[FMath::Min(Index + 1, Count - 1)] - Line[FMath::Max(Index - 1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
			// Carried from ring to ring, so the tube never twists on itself.
			Side = (Side - Along * (Side | Along)).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			const FVector Other = Along ^ Side;
			for (int32 Step = 0; Step < Round; ++Step)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Step / Round;
				const FVector Out = Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
				Points.Add(Line[Index] + Out * Wide[Index]);
				Normals.Add(Out);
				Uvs.Add(FVector2D(static_cast<double>(Index) / (Count - 1), static_cast<double>(Step) / Round));
				Colours.Add(Colour);
				Tangents.Add(FProcMeshTangent(Along, false));
				if (Index + 1 < Count)
				{
					const int32 A = First + Index * Round + Step, B = First + Index * Round + (Step + 1) % Round;
					Faces.Append({ A, A + Round, B, B, A + Round, B + Round });
				}
			}
		}
	}
};

UAshenFountain::UAshenFountain()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UAshenFountain* UAshenFountain::Raise(AActor* Owner, const FVector& At)
{
	UAshenFountain* Made = NewObject<UAshenFountain>(Owner);
	Made->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Made->SetupAttachment(Owner->GetRootComponent());
	Made->RegisterComponent();
	Made->SetWorldLocation(At);
	Made->Build();
	return Made;
}

void UAshenFountain::Build()
{
	UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/AshenDescent/Relics/water_ball/StaticMeshes/water_ball.water_ball"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Ball)
	{
		Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}
	Water = Piece(this, Ball, Skin(TEXT("M_FountainOrb"), this), FTransform::Identity, false, true);
	Ward = Piece(this, Ball, Skin(TEXT("M_FountainWard"), this), FTransform::Identity, false, false);
	UMaterialInstanceDynamic* Wet = Skin(TEXT("M_FountainWater"), this);
	Threads = Fix<UProceduralMeshComponent>(this, FTransform::Identity);
	Threads->SetMobility(EComponentMobility::Movable);
	Threads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Threads->SetCanEverAffectNavigation(false);
	Threads->SetCastShadow(false);
	Threads->bUseAsyncCooking = true;
	Threads->RegisterComponent();
	Threads->SetMaterial(0, Wet);

	// Cut crystals on the four prongs that hold it.
	FAshenRelicLook Look;
	Look.Light = FLinearColor(0.22f, 0.72f, 1.f);
	if (UMaterialInstanceDynamic* Gem = RelicSkin(this, Look, true))
	{
		Gem->SetScalarParameterValue(TEXT("GemPower"), 0.9f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const double Angle = Index * UE_DOUBLE_HALF_PI;
			Piece(this, Relic(TEXT("portal_crystal")), Gem, FTransform(FRotator(0.f, Index * 71.f, 0.f), FromAd(FMath::Cos(Angle) * 21.2, 55.0, FMath::Sin(Angle) * 21.2), FVector(0.46, 0.46, 0.52)), false, false);
		}
	}

	auto Many = [this](const TCHAR* Shape, UMaterialInterface* Paint, int32 Count, int32 Numbers)
	{
		UInstancedStaticMeshComponent* Made = Fix<UInstancedStaticMeshComponent>(this, FTransform::Identity);
		Made->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		Made->SetNumCustomDataFloats(Numbers);
		Made->SetMaterial(0, Paint);
		Made->RegisterComponent();
		TArray<FTransform> None;
		None.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Count);
		Made->AddInstances(None, false, false);
		return Made;
	};
	Drops = Many(TEXT("/Engine/BasicShapes/Sphere.Sphere"), Wet, Falling * (1 + Splash) + 8, 0);
	int32 Strokes = 0;
	for (int32 Index = 0; Index < 6 + 16; ++Index)
	{
		Strokes += Signs()[Index % 4].Num();
	}
	Runes = Many(TEXT("/Engine/BasicShapes/Cube.Cube"), Skin(TEXT("M_FountainRune"), this), Strokes + 8, 3);
	Lamp = Light(this, FromAd(0.0, 60.0, 0.0), FLinearColor(0.28f, 0.78f, 1.f), 26.f, 950.f);
	Lamp->SetSourceRadius(45.f);
	TickComponent(0.f, LEVELTICK_All, nullptr);
}

bool UAshenFountain::Near(const FVector& Location, float Far) const
{
	const FVector Off = Location - GetComponentLocation();
	return Off.Size2D() < Far && FMath::Abs(Off.Z) < 400.0;
}

void UAshenFountain::Drink(AActor* Hero)
{
	Drinking = 3.f;
	AshenVoice::Play(this, TEXT("heal"), 0.8f);
	if (UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->Tell(TEXT("You drink from the Healing Fountain."), 4.f);
	}
}

void UAshenFountain::Restore(float DeltaTime)
{
	HealthOn -= DeltaTime;
	ManaOn -= DeltaTime;
	Drinking -= DeltaTime;
	ACharacter* Hero = PlayingIn(this) && !GetOwner()->IsHidden() ? Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)) : nullptr;
	Guest = Hero && AshenCombat::IsAlive(Hero) && Near(Hero->GetActorLocation(), Reaches) ? Hero : nullptr;
	if (!Guest.IsValid())
	{
		return;
	}
	// A twentieth of health a second and a little more of mana; more at rest, and most while drinking.
	const bool bRest = Hero->GetVelocity().Size2D() < 10.0, bDeep = Drinking > 0.f;
	auto Fill = [&](const TCHAR* Now, const TCHAR* Most, float Share, float& On)
	{
		const double Has = AshenCombat::GetNumber(Hero, Now), Full = AshenCombat::GetNumber(Hero, Most);
		if (Has < Full - 0.01)
		{
			AshenCombat::SetNumber(Hero, Now, FMath::Min(Has + Full * Share * DeltaTime, Full));
			On = 0.6f;
		}
	};
	Fill(TEXT("Current HP"), TEXT("Max HP"), bDeep ? 0.25f : bRest ? 0.08f : 0.05f, HealthOn);
	Fill(TEXT("CurrentMana"), TEXT("MaxMana"), bDeep ? 0.25f : bRest ? 0.10f : 0.06f, ManaOn);
	if (!bTold && (HealthOn > 0.f || ManaOn > 0.f))
	{
		bTold = true;
		if (UAshenKitComponent* Kit = Hero->FindComponentByClass<UAshenKitComponent>())
		{
			Kit->Tell(TEXT("The Healing Fountain restores you while you stay near it. Press F to drink."), 6.f);
		}
	}
}

void UAshenFountain::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (ThisTickFunction)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		Restore(DeltaTime);
	}
	Time += DeltaTime;
	// Nobody sees it from the far end of town, or from indoors.
	const APlayerCameraManager* Eye = PlayingIn(this) ? UGameplayStatics::GetPlayerCameraManager(this, 0) : nullptr;
	if (ThisTickFunction && Eye && FVector::DistSquared(Eye->GetCameraLocation(), GetComponentLocation()) > FMath::Square(9000.0))
	{
		return;
	}
	const double T = Time, Tau = UE_DOUBLE_TWO_PI, Mid = 64.0 + FMath::Sin(T * 1.1) * 1.6;
	const bool bDeep = Drinking > 0.f;
	const FVector Heart = FromAd(0.0, Mid, 0.0);
	if (Water)
	{
		Water->SetRelativeTransform(FTransform(FQuat::Identity, Heart, FVector((11.2 + FMath::Sin(T * 1.3) * 0.25) * AdUnit / 50.0)));
	}
	if (Ward)
	{
		Ward->SetRelativeTransform(FTransform(FQuat::Identity, Heart, FVector((13.4 + FMath::Sin(T * 2.3) * 0.4) * AdUnit / 50.0)));
	}
	if (Lamp)
	{
		Lamp->SetRelativeLocation(Heart);
		Lamp->SetIntensity((26.f + 3.f * FMath::Sin(T * 2.1) + 2.f * FMath::Sin(T * 5.3)) * (bDeep ? 2.2f : 1.f));
	}

	FThreads Made;
	const FLinearColor Clear(0.30f, 0.82f, 1.f), Magic(0.36f, 0.28f, 1.f);
	auto Arc = [&](double Radius, double Tilt, double Yaw, double From, double Long, double Wide, const FLinearColor& Colour)
	{
		TArray<FVector> Line;
		TArray<double> Wides;
		constexpr int32 Many = 26;
		for (int32 Index = 0; Index <= Many; ++Index)
		{
			const double U = static_cast<double>(Index) / Many, A = From + U * Long;
			const double X = FMath::Cos(A) * Radius, Y = FMath::Sin(A) * Radius * FMath::Sin(Tilt), Z = FMath::Sin(A) * Radius * FMath::Cos(Tilt);
			Line.Add(Heart + FromAd(X * FMath::Cos(Yaw) - Z * FMath::Sin(Yaw), Y, X * FMath::Sin(Yaw) + Z * FMath::Cos(Yaw)));
			// Beads run along it, as they do on any thread of water.
			Wides.Add(AdUnit * (Wide * FMath::Pow(FMath::Sin(U * UE_DOUBLE_PI), 0.8) * (1.0 + 0.28 * FMath::Sin(U * 21.0 - T * 6.0 + From)) + 0.02));
		}
		Made.Add(Line, Wides, Colour);
	};
	const double Tilts[] = { 0.5, -0.7, 1.2 }, Yaws[] = { 0.0, 2.1, 4.2 }, Paces[] = { 1.3, -1.0, 1.6 }, Slow[] = { 0.9, -0.7, 1.1 }, Leans[] = { 0.35, -0.6, 1.1 };
	for (int32 K = 0; K < 3; ++K)
	{
		// Wide rings round the water, and brighter currents that slide over its skin.
		Arc(17.0 + K * 2.5, Tilts[K], Yaws[K], T * Paces[K] + K * 2, 2.4, 0.62, Clear);
		Arc(11.7, Leans[K], Yaws[K], T * Slow[K] + K * 2, 2.2, 0.42, K == 1 ? Magic : Clear);
	}
	// Four streams that wind up out of the basin into it.
	for (int32 K = 0; K < 4; ++K)
	{
		const double Phase = FMath::Fmod(T * 0.35 + K / 4.0, 1.0), Start = K / 4.0 * Tau + T * 0.3;
		TArray<FVector> Line;
		TArray<double> Wides;
		constexpr int32 Many = 24;
		for (int32 Index = 0; Index <= Many; ++Index)
		{
			const double V = static_cast<double>(Index) / Many, U = FMath::Min(1.0, Phase * 1.25 - 0.25 + V * 0.42);
			const double Up = FMath::Max(U, 0.0), Radius = 44.0 * (1.0 - Up) + 8.0 * Up, A = Start + Up * 3.2;
			Line.Add(FromAd(FMath::Cos(A) * Radius, 19.2 + (Mid - 8.0 - 19.2) * FMath::Pow(Up, 1.4) + V * 0.01, FMath::Sin(A) * Radius));
			const double Ends = FMath::Min(1.0, FMath::Min(V, 1.0 - V) * 5.0);
			Wides.Add(AdUnit * (U <= 0.0 || U >= 1.0 ? 0.02 : (1.05 - 0.45 * Up) * Ends * (1.0 + 0.3 * FMath::Sin(V * 17.0 - T * 8.0 + K)) + 0.02));
		}
		Made.Add(Line, Wides, Clear);
	}
	// And one that reaches out to whoever it is restoring.
	{
		const bool bOn = Guest.IsValid() && (HealthOn > 0.f || ManaOn > 0.f || bDeep);
		Reached = FMath::FInterpTo(Reached, bOn ? 1.f : 0.f, DeltaTime, 4.f);
		const FVector To = Guest.IsValid() ? GetComponentTransform().InverseTransformPosition(Guest->GetActorLocation() + FVector(0.0, 0.0, 25.0)) : LastTo;
		LastTo = To;
		TArray<FVector> Line;
		TArray<double> Wides;
		constexpr int32 Many = 30;
		for (int32 Index = 0; Index <= Many; ++Index)
		{
			const double U = static_cast<double>(Index) / Many, V = U * Reached;
			FVector At = FMath::Lerp(Heart, To, V);
			At.Z += FMath::Sin(V * UE_DOUBLE_PI) * 14.0 * AdUnit;
			Line.Add(At + FVector(FMath::Sin(U * 9.0 + T * 3.0), FMath::Cos(U * 8.0 + T * 2.6), 0.0) * 4.0);
			Wides.Add(Reached < 0.02f ? 0.01 : AdUnit * (0.62 + 0.26 * FMath::Sin((U * 6.0 - T * 5.0) * UE_DOUBLE_PI)) * FMath::Min(1.0, (1.0 - U) * 8.0 + 0.15));
		}
		Made.Add(Line, Wides, HealthOn > 0.f ? FLinearColor(0.32f, 1.f, 0.5f) : FLinearColor(0.3f, 0.6f, 1.f));
	}
	if (Threads->GetNumSections() == 0)
	{
		Threads->CreateMeshSection_LinearColor(0, Made.Points, Made.Faces, Made.Normals, Made.Uvs, Made.Colours, Made.Tangents, false);
	}
	else
	{
		Threads->UpdateMeshSection_LinearColor(0, Made.Points, Made.Normals, Made.Uvs, Made.Colours, Made.Tangents);
	}

	// Drops fall back into the pool, each longer the faster it falls, and throw up a crown where they land.
	const FTransform None(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	TArray<FTransform> Wet;
	for (int32 K = 0; K < Falling; ++K)
	{
		const double Phase = FMath::Fmod(T * 0.62 + K * 0.618, 1.0), Born = T - Phase / 0.62, A = K * 2.399 + Born * 0.4, Out = 11.0 + Phase * (12.0 + 9.0 * FMath::Frac(K * 0.37 + FMath::FloorToDouble(T * 0.62 + K * 0.618) * 0.51));
		const double High = Mid - 9.0 - Phase * Phase * (Mid - 28.0), Size = 0.75 + 0.35 * FMath::Frac(K * 0.73);
		Wet.Add(High < 19.0 ? None : FTransform(FQuat::Identity, FromAd(FMath::Cos(A) * Out, High, FMath::Sin(A) * Out), FVector(Size, Size, Size * (1.0 + Phase * 1.1)) * AdUnit * 2.0 / 100.0));
		// It meets the water when it has fallen the whole way.
		const double Age = Phase - 0.84, End = Out;
		for (int32 Bit = 0; Bit < Splash; ++Bit)
		{
			const double Turn = Bit * Tau / Splash + K, Gone = Age / 0.16;
			const bool bUp = High < 21.5 && Gone > 0.0;
			Wet.Add(!bUp ? None : FTransform(FQuat::Identity, FromAd(FMath::Cos(A) * End + FMath::Cos(Turn) * (1.0 + Gone * 3.2), 19.4 + Gone * (1.0 - Gone) * 14.0, FMath::Sin(A) * End + FMath::Sin(Turn) * (1.0 + Gone * 3.2)), FVector(0.34 * (1.0 - Gone * 0.6)) * AdUnit * 2.0 / 100.0));
		}
	}
	// Bubbles of it rise about the guest.
	for (int32 K = 0; K < 8; ++K)
	{
		const double Phase = FMath::Fmod(T * 0.7 + K / 8.0, 1.0), A = K * 2.4 + T * 0.6;
		Wet.Add(Reached < 0.5f ? None : FTransform(FQuat::Identity, LastTo + FVector(FMath::Cos(A) * 45.0, FMath::Sin(A) * 45.0, -110.0 + Phase * 200.0), FVector((0.8 * (1.0 - Phase) + 0.25) * AdUnit * 1.4 / 100.0)));
	}
	Drops->BatchUpdateInstancesTransforms(0, Wet, false, true, true);

	// Its signs: six that circle the water, and a turning ring of them on the stone round the basin.
	TArray<FTransform> Bars;
	int32 Bar = 0;
	auto Write = [&](int32 Sign, const FVector& At, const FVector& Right, const FVector& Up, const FVector& Face, double Size, float Power)
	{
		const FLinearColor Ink = SignColours[Sign] * Power;
		for (const FVector4f& Stroke : Signs()[Sign])
		{
			const FVector A = At + (Right * Stroke.X - Up * Stroke.Y) * Size * AdUnit, B = At + (Right * Stroke.Z - Up * Stroke.W) * Size * AdUnit;
			Bars.Add(FTransform(FRotationMatrix::MakeFromZX((B - A).GetSafeNormal(), Face).ToQuat(), (A + B) / 2.0, FVector(0.34 * Size, 0.52 * Size, (B - A).Size() / AdUnit + 0.42 * Size) * AdUnit / 100.0));
			Runes->SetCustomDataValue(Bar, 0, Ink.R, false);
			Runes->SetCustomDataValue(Bar, 1, Ink.G, false);
			Runes->SetCustomDataValue(Bar, 2, Ink.B, false);
			++Bar;
		}
	};
	auto Awake = [&](int32 Sign) { return bDeep || (Sign == 0 ? HealthOn > 0.f : Sign >= 2 && ManaOn > 0.f); };
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const int32 Sign = Index % 4;
		const double A = T * 0.45 + Index / 6.0 * Tau;
		const FVector Face = FromAd(FMath::Cos(A), 0.0, FMath::Sin(A)).GetSafeNormal();
		Write(Sign, FromAd(FMath::Cos(A) * 28.0, Mid + 4.0 + FMath::Sin(T * 2.0 + Index) * 2.0, FMath::Sin(A) * 28.0), FVector::UpVector ^ -Face, FVector::UpVector, Face, Awake(Sign) ? 1.05 : 0.85, Awake(Sign) ? 2.6f : 1.1f + 0.35f * FMath::Sin(T * 1.6 + Index));
	}
	for (int32 Index = 0; Index < 16; ++Index)
	{
		const int32 Sign = Index % 4;
		const double A = -T * 0.06 + Index / 16.0 * Tau;
		const FVector Out = FromAd(FMath::Cos(A), 0.0, FMath::Sin(A)).GetSafeNormal();
		Write(Sign, FromAd(FMath::Cos(A) * 66.5, 9.5, FMath::Sin(A) * 66.5), FVector::UpVector ^ -Out, -Out, FVector::UpVector, 0.62, Awake(Sign) ? 2.f : 0.6f + 0.25f * FMath::Sin(T * 1.4 + Index));
	}
	while (Bars.Num() < Runes->GetInstanceCount())
	{
		Bars.Add(None);
	}
	Runes->BatchUpdateInstancesTransforms(0, Bars, false, true, true);
}
