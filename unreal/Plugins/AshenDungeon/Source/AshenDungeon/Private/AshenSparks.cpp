#include "AshenSparks.h"

#include "AshenKitComponent.h"
#include "AshenShards.h"
#include "GameFramework/Pawn.h"

#include "AshenFlow.h"
#include "NiagaraComponent.h"
#include "NiagaraEmitterInstance.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Centimetres per unit of the web game.
	constexpr float Unit = 4.f;

	// Particle shapes, numbered as in the web game's particle shader.
	constexpr int32 GlowShape = 0;
	constexpr int32 FlameShape = 1;
	constexpr int32 SparkShape = 2;
	constexpr int32 SmokeShape = 3;
	constexpr int32 StarShape = 9;
	constexpr int32 RuneShape = 10;
	constexpr int32 RingShape = 11;
	constexpr int32 CrescentShape = 16;
	constexpr int32 HexShape = 20;
	constexpr int32 RayShape = 23;

	const FLinearColor Ember(1.f, 0.48f, 0.12f);
	const FLinearColor Gold(1.f, 0.75f, 0.3f);
	const FLinearColor Pale(1.f, 0.97f, 0.85f);
	const FLinearColor Soot(0.16f, 0.13f, 0.12f);
	const FLinearColor HolyGold(1.f, 0.88f, 0.5f);
	const FLinearColor Violet(0.69f, 0.44f, 1.f);
	const FLinearColor Azure(0.48f, 0.72f, 1.f);
	const FLinearColor Steel(0.91f, 0.91f, 0.94f);

	float Between(float Low, float High) { return FMath::FRandRange(Low, High); }

	/** How many particles a stream releases this frame. */
	int32 Count(float Amount)
	{
		return FMath::FloorToInt(Amount) + (FMath::FRand() < FMath::Frac(Amount) ? 1 : 0);
	}

	/** A point on the floor around the centre, in game units. */
	FVector Disc(float Radius, bool bRim)
	{
		const float Angle = Between(0.f, UE_TWO_PI);
		const float Distance = bRim ? Radius * Between(0.85f, 1.f) : Radius * FMath::Sqrt(FMath::FRand());
		return FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
	}
}

/** A layer waiting its turn. */
struct FAshenFlowLayer
{
	AshenFlow::FLayer Layer;
};

FAshenLook FAshenLook::Of(FName Element)
{
	auto Hex = [](uint32 Value)
	{
		return FLinearColor(((Value >> 16) & 255) / 255.f, ((Value >> 8) & 255) / 255.f, (Value & 255) / 255.f);
	};
	FAshenLook Look;
	Look.Element = Element;
	uint32 Main = 0x6ab0ff, Second = 0xc58cf0;
	if (Element == TEXT("Fire")) { Main = 0xff6a2a; Second = 0xffd23a; }
	else if (Element == TEXT("Ice")) { Main = 0x8fe3ff; Second = 0xffffff; }
	else if (Element == TEXT("Lightning")) { Main = 0xffee55; Second = 0xffffff; }
	else if (Element == TEXT("Nature")) { Main = 0x8bd17c; Second = 0x4a8a3a; }
	else if (Element == TEXT("Death")) { Main = 0xb06ae0; Second = 0x7aff9a; }
	else if (Element == TEXT("Holy")) { Main = 0xffe9a0; Second = 0xffffff; }
	else if (Element == TEXT("Water")) { Main = 0x2f8cff; Second = 0xa8d8ff; }
	else if (Element == TEXT("Earth")) { Main = 0xb08a54; Second = 0xe0c890; }
	else if (Element == TEXT("Wind")) { Main = 0xbfeee0; Second = 0xffffff; }
	else if (Element == TEXT("Blade")) { Main = 0xe8e8f0; Second = 0xaab4c8; }
	else if (Element == TEXT("Shadow")) { Main = 0xa070d0; Second = 0x5a4a8a; }
	else if (Element == TEXT("Primal")) { Main = 0xff7a2a; Second = 0xc83a1a; }
	Look.Main = Hex(Main);
	Look.Second = Hex(Second);
	return Look;
}

AAshenSparks::AAshenSparks()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the camera has moved, so the particles face it.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));

	Quads = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Quads"));
	Quads->SetupAttachment(RootComponent);
	Quads->SetStaticMesh(Plane.Object);
	Quads->SetUsingAbsoluteLocation(true);
	Quads->SetUsingAbsoluteRotation(true);
	Quads->SetUsingAbsoluteScale(true);
	Quads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quads->SetCanEverAffectNavigation(false);
	Quads->SetCastShadow(false);
	Quads->NumCustomDataFloats = 8;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->IntensityUnits = ELightUnits::Candelas;
	Glow->Intensity = 0.f;
	Glow->AttenuationRadius = 700.f;
	Glow->CastShadows = false;
}

AAshenSparks* AAshenSparks::Play(UWorld* World, const FVector& Location, EAshenSpell Spell, float Radius, float Duration, AActor* AttachTo, const FAshenLook* Look)
{
	AAshenSparks* Effect = World ? World->SpawnActor<AAshenSparks>(Location, FRotator::ZeroRotator) : nullptr;
	if (!Effect)
	{
		return nullptr;
	}
	Effect->Spell = Spell;
	Effect->Radius = Radius;
	Effect->Duration = Duration;
	Effect->LastLocation = Location;
	if (Look)
	{
		Effect->Look = *Look;
	}
	if (AttachTo)
	{
		Effect->AttachToActor(AttachTo, FAttachmentTransformRules::KeepWorldTransform);
	}
	Effect->bFlowing = AshenFlow::Ready();
	if (Look && !Look->Skill.IsNone() && !AttachTo && (Spell == EAshenSpell::Strike || Spell == EAshenSpell::Nova))
	{
		// A hero's heavier skills leave something standing, and are felt.
		const FName Element = Look->Element;
		const bool bRing = Spell == EAshenSpell::Nova;
		if (!bRing || (Radius >= 150.f && (Element == TEXT("Ice") || Element == TEXT("Earth") || Element == TEXT("Primal") || Element == TEXT("Nature") || Element == TEXT("Shadow") || Element == TEXT("Death"))))
		{
			AAshenShards::Play(World, Location, Element, Look->Skill, Look->Main, bRing ? Radius : FMath::Max(Radius, 190.f), bRing, bRing ? 0.f : 0.22f);
		}
		const APawn* Hero = UGameplayStatics::GetPlayerPawn(World, 0);
		if (UAshenKitComponent* Kit = Hero && FVector::Dist(Hero->GetActorLocation(), Location) < 1400.f ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
		{
			Kit->Shake(bRing ? 0.22f : 0.32f);
		}
	}
	Effect->Quads->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenSpell.M_AshenSpell")));

	FColor LightColor(255, 140, 50);
	switch (Spell)
	{
	case EAshenSpell::FireTrail: Effect->Light = 25.f; break;
	case EAshenSpell::FireBurst: Effect->Light = 40.f; break;
	case EAshenSpell::BurningGround: Effect->Light = 30.f; break;
	case EAshenSpell::Barrier: Effect->Light = 8.f; LightColor = FColor(150, 130, 255); break;
	case EAshenSpell::Heal: Effect->Light = 20.f; LightColor = FColor(255, 230, 160); break;
	case EAshenSpell::Slash: Effect->Light = 18.f; LightColor = FColor(220, 225, 255); break;
	case EAshenSpell::HitSpark: Effect->Light = 8.f; LightColor = FColor(255, 230, 180); break;
	case EAshenSpell::BlockClang: Effect->Light = 15.f; LightColor = FColor(255, 200, 90); break;
	case EAshenSpell::ShotTrail: Effect->Light = 20.f; break;
	case EAshenSpell::ShotBurst: Effect->Light = 25.f; break;
	case EAshenSpell::CastFlash: Effect->Light = 14.f; break;
	case EAshenSpell::Nova: Effect->Light = 35.f; break;
	case EAshenSpell::Strike: Effect->Light = 45.f; break;
	case EAshenSpell::Arc: Effect->Light = 20.f; break;
	case EAshenSpell::Rise: Effect->Light = 15.f; break;
	case EAshenSpell::Field: Effect->Light = 18.f; break;
	case EAshenSpell::Pulse: Effect->Light = 0.f; break;
	}
	if (Spell >= EAshenSpell::ShotTrail)
	{
		LightColor = Effect->Look.Main.ToFColor(false);
	}
	Effect->Glow->SetLightColor(FLinearColor(LightColor));
	if (Effect->bFlowing)
	{
		if (Spell == EAshenSpell::FireTrail || Spell == EAshenSpell::FireBurst || Spell == EAshenSpell::BurningGround)
		{
			Effect->Look.Element = TEXT("Fire");
		}
		else if (!Look && (Spell == EAshenSpell::Heal || Spell == EAshenSpell::Slash))
		{
			Effect->Look = FAshenLook::Of(Spell == EAshenSpell::Heal ? TEXT("Holy") : TEXT("Blade"));
		}
		// A line waits to be told where it goes.
		if (Spell != EAshenSpell::Arc)
		{
			Effect->Pour(FVector::ZeroVector);
		}
		return Effect;
	}
	Effect->Burst();
	Effect->Draw();
	return Effect;
}

void AAshenSparks::Pour(const FVector& To)
{
	USceneComponent* On = GetAttachParentActor() ? RootComponent.Get() : nullptr;
	for (const AshenFlow::FLayer& Each : AshenFlow::Compose(Spell, Look, Radius, Duration, To))
	{
		if (Each.Delay > 0.f)
		{
			TSharedPtr<FAshenFlowLayer> Later = MakeShared<FAshenFlowLayer>();
			Later->Layer = Each;
			Coming.Emplace(Each.Delay, Later);
		}
		else if (UNiagaraComponent* Made = AshenFlow::Spawn(GetWorld(), On, GetActorLocation(), Each))
		{
			Flows.Add(Made);
		}
	}
}

FString AAshenSparks::Ask(UNiagaraComponent* Flow)
{
	if (!Flow || !Flow->GetAsset())
	{
		return TEXT("nothing");
	}
	FString Out = FString::Printf(TEXT("ready %d active %d"), Flow->GetAsset()->IsReadyToRun(), Flow->IsActive());
#if WITH_EDITORONLY_DATA
	Out += FString::Printf(TEXT(" waiting %d"), Flow->GetAsset()->HasOutstandingCompilationRequests());
#endif
	if (FNiagaraSystemInstanceControllerPtr Hand = Flow->GetSystemInstanceController())
	{
		if (FNiagaraSystemInstance* Running = Hand->GetSystemInstance_Unsafe())
		{
			Out += FString::Printf(TEXT(" state %d"), int32(Running->GetActualExecutionState()));
			for (const auto& Each : Running->GetEmitters())
			{
				Out += FString::Printf(TEXT(" [%d particles, state %d]"), Each->GetNumParticles(), int32(Each->GetExecutionState()));
			}
		}
	}
	return Out;
}

bool AAshenSparks::Bake(UNiagaraSystem* System)
{
#if WITH_EDITOR
	if (System)
	{
		// The sheet a fluid is drawn from is handed over when it is played, so that one system serves for all of them.
		const FNiagaraVariable Skin(FNiagaraTypeDefinition(UMaterialInterface::StaticClass()), TEXT("User.Skin"));
		for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
			{
				for (UNiagaraRendererProperties* Each : Data->GetRenderers())
				{
					if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Each); Sprite && Sprite->SubImageSize.X > 1.0)
					{
						if (System->GetExposedParameters().IndexOf(Skin) == INDEX_NONE)
						{
							System->GetExposedParameters().AddParameter(Skin, true, false);
							System->GetExposedParameters().SetUObject(Sprite->Material, Skin);
						}
						Sprite->MaterialUserParamBinding.Parameter = Skin;
					}
				}
			}
		}
		System->RequestCompile(true);
		System->WaitForCompilationComplete(true, false);
		return System->IsReadyToRun();
	}
#endif
	return false;
}

void AAshenSparks::Stop()
{
	bStopped = true;
	Coming.Reset();
	for (UNiagaraComponent* Each : Flows)
	{
		if (IsValid(Each))
		{
			// What is already in the air finishes its flight.
			Each->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			Each->Deactivate();
		}
	}
}

AAshenSparks::FMote& AAshenSparks::Add(int32 Type, const FVector& Offset, const FLinearColor& Color, float Life, float StartSize, float EndSize)
{
	FMote& Mote = Motes.AddDefaulted_GetRef();
	Mote.Type = Type;
	Mote.Position = GetActorLocation() + Offset * Unit;
	Mote.Color = Color;
	Mote.Life = Life;
	Mote.StartSize = StartSize;
	Mote.EndSize = EndSize;
	Mote.Seed = Between(0.f, 9.f);
	return Mote;
}

/** The shape each element sheds. */
static int32 ShapeOf(FName Element)
{
	return Element == TEXT("Fire") || Element == TEXT("Primal") ? FlameShape : Element == TEXT("Ice") ? HexShape
		: Element == TEXT("Arcane") || Element == TEXT("Death") || Element == TEXT("Shadow") ? RuneShape
		: Element == TEXT("Lightning") || Element == TEXT("Earth") ? SparkShape
		: Element == TEXT("Blade") || Element == TEXT("Wind") ? CrescentShape : StarShape;
}

void AAshenSparks::Jag(const FVector& From, const FVector& To, float Stray, float Thick, float Life)
{
	const int32 Pieces = FMath::Clamp(FMath::RoundToInt(FVector::Dist(From, To) / 55.f), 3, 16);
	FVector Last = From;
	for (int32 Index = 1; Index <= Pieces; ++Index)
	{
		FVector Next = FMath::Lerp(From, To, Index / static_cast<float>(Pieces));
		if (Index < Pieces)
		{
			Next += FVector(Between(-Stray, Stray), Between(-Stray, Stray), Between(-Stray, Stray));
		}
		const FVector Run = Next - Last;
		// A coloured length with a thinner pale core, each drawn out along its run.
		for (int32 Core = 0; Core < 2; ++Core)
		{
			const float Size = Core ? Thick * 0.45f : Thick;
			FMote& Piece = Add(SparkShape, FVector::ZeroVector, Core ? Pale : Look.Main, Life, Size, Size * 0.4f);
			Piece.Position = (Last + Next) / 2.f;
			Piece.Velocity = Run.GetSafeNormal() * 0.01f;
			Piece.Drag = 0.f;
			Piece.Stretch = FMath::Max(Run.Size() * 0.65f / (Size * Unit), 1.f);
		}
		Last = Next;
	}
}

void AAshenSparks::Line(UWorld* World, const FVector& From, const FVector& To, const FAshenLook& LineLook)
{
	AAshenSparks* Effect = Play(World, From, EAshenSpell::Arc, 0.f, 0.f, nullptr, &LineLook);
	if (!Effect)
	{
		return;
	}
	if (Effect->bFlowing)
	{
		Effect->Pour(To - From);
		return;
	}
	const bool bLightning = LineLook.Element == TEXT("Lightning");
	Effect->Jag(From, To, bLightning ? 38.f : 9.f, 3.2f, 0.3f);
	if (bLightning)
	{
		Effect->Jag(From, To, 55.f, 1.6f, 0.2f);
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		FMote& Mite = Effect->Add(ShapeOf(LineLook.Element), FVector::ZeroVector, LineLook.Second, Between(0.25f, 0.5f), 3.f, 0.5f);
		Mite.Position = FMath::Lerp(From, To, FMath::FRand());
		Mite.Velocity = FVector(Between(-20.f, 20.f), Between(-20.f, 20.f), Between(-10.f, 30.f));
	}
	Effect->Draw();
}

/** What a spell releases the moment it starts. */
void AAshenSparks::Burst()
{
	auto Sparks = [this](int32 Number, const FLinearColor& Color, float Speed, float Lift)
	{
		for (int32 Index = 0; Index < Number; ++Index)
		{
			FMote& Spark = Add(SparkShape, FVector::ZeroVector, Color, Between(0.25f, 0.7f), 2.4f, 0.5f);
			Spark.Velocity = Disc(1.f, true) * Between(0.4f, 1.f) * Speed + FVector(0.f, 0.f, Between(0.2f, 1.f) * Lift);
			Spark.Stretch = 3.5f;
			Spark.Gravity = 220.f;
			Spark.Drag = 1.2f;
		}
	};

	switch (Spell)
	{
	case EAshenSpell::FireBurst:
		Add(RayShape, FVector::ZeroVector, FLinearColor(1.f, 0.85f, 0.6f), 0.28f, 20.f, 34.f);
		Add(RingShape, FVector::ZeroVector, Ember, 0.4f, 6.f, 34.f);
		for (int32 Index = 0; Index < 22; ++Index)
		{
			FMote& Flame = Add(FlameShape, FVector::ZeroVector, Ember, Between(0.25f, 0.5f), Between(8.f, 13.f), Between(3.f, 5.f));
			Flame.Velocity = Disc(1.f, false) * Between(50.f, 90.f) + FVector(0.f, 0.f, Between(-10.f, 60.f));
			Flame.Stretch = 1.5f;
			Flame.Drag = 4.f;
		}
		for (int32 Index = 0; Index < 7; ++Index)
		{
			FMote& Puff = Add(SmokeShape, Disc(6.f, false), Soot, Between(0.9f, 1.5f), 8.f, Between(20.f, 28.f));
			Puff.Velocity = FVector(Between(-10.f, 10.f), Between(-10.f, 10.f), Between(14.f, 30.f));
			Puff.Alpha = 0.5f;
		}
		Sparks(28, Gold, 130.f, 140.f);
		break;

	case EAshenSpell::Slash:
	{
		const float Reach = Radius / Unit;
		FMote& Wave = Add(RingShape, FVector(0.f, 0.f, -15.f), Steel, 0.35f, 10.f, Reach * 1.3f);
		Wave.bFlat = true;
		for (int32 Index = 0; Index < 14; ++Index)
		{
			const float Angle = Index / 14.f * UE_TWO_PI;
			const FVector Away(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			FMote& Blade = Add(CrescentShape, Away * Reach * 0.3f, Steel, 0.32f, 11.f, 17.f);
			Blade.Velocity = Away * Reach * 4.f;
			Blade.Turn = Between(-0.6f, 0.6f);
			Blade.TurnRate = 5.f;
			Blade.Drag = 3.f;
		}
		for (int32 Index = 0; Index < 30; ++Index)
		{
			FMote& Glint = Add(StarShape, Disc(Reach, false), Pale, Between(0.25f, 0.5f), Between(3.f, 5.f), 0.5f);
			Glint.Turn = Between(0.f, 6.f);
		}
		Sparks(30, Steel, 200.f, 60.f);
		break;
	}

	case EAshenSpell::HitSpark:
		Add(StarShape, FVector::ZeroVector, Pale, 0.18f, 14.f, 5.f);
		Sparks(12, Gold, 90.f, 100.f);
		break;

	case EAshenSpell::BlockClang:
		Add(RayShape, FVector::ZeroVector, Gold, 0.22f, 12.f, 18.f);
		Add(RingShape, FVector::ZeroVector, Pale, 0.25f, 4.f, 18.f);
		Sparks(20, Gold, 110.f, 90.f);
		break;

	case EAshenSpell::CastFlash:
		Add(GlowShape, FVector::ZeroVector, Look.Main, 0.22f, 9.f, 3.f);
		Add(StarShape, FVector::ZeroVector, Look.Second, 0.2f, 8.f, 3.f);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			FMote& Mite = Add(GlowShape, Disc(3.f, false), FMath::RandBool() ? Look.Main : Look.Second, Between(0.2f, 0.45f), 2.5f, 0.5f);
			Mite.Velocity = FVector(Between(-35.f, 35.f), Between(-35.f, 35.f), Between(-10.f, 45.f));
		}
		break;

	case EAshenSpell::ShotBurst:
		Add(GlowShape, FVector::ZeroVector, Look.Main, 0.25f, 14.f, 22.f);
		Add(RingShape, FVector::ZeroVector, Look.Second, 0.32f, 4.f, 22.f);
		if (Look.Element == TEXT("Fire"))
		{
			for (int32 Index = 0; Index < 12; ++Index)
			{
				FMote& Flame = Add(FlameShape, FVector::ZeroVector, Look.Main, Between(0.2f, 0.4f), Between(6.f, 10.f), 3.f);
				Flame.Velocity = Disc(1.f, false) * Between(40.f, 70.f) + FVector(0.f, 0.f, Between(-5.f, 40.f));
				Flame.Stretch = 1.5f;
				Flame.Drag = 4.f;
			}
		}
		else if (Look.Element == TEXT("Death"))
		{
			for (int32 Index = 0; Index < 6; ++Index)
			{
				FMote& Puff = Add(SmokeShape, Disc(4.f, false), Look.Main * 0.35f, Between(0.6f, 1.f), 6.f, Between(16.f, 22.f));
				Puff.Velocity = FVector(Between(-10.f, 10.f), Between(-10.f, 10.f), Between(8.f, 22.f));
				Puff.Alpha = 0.6f;
			}
		}
		else
		{
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const int32 Shape = Look.Element == TEXT("Ice") ? HexShape : Look.Element == TEXT("Arcane") ? RuneShape : StarShape;
				FMote& Shard = Add(Shape, Disc(9.f, false), Look.Second, Between(0.3f, 0.55f), Between(4.f, 6.f), 1.f);
				Shard.Velocity = Disc(1.f, true) * Between(20.f, 45.f) + FVector(0.f, 0.f, Between(-10.f, 30.f));
				Shard.Turn = Between(0.f, 6.f);
			}
		}
		Sparks(16, Look.Second, 100.f, 80.f);
		break;

	case EAshenSpell::Nova:
	{
		const float Reach = Radius / Unit;
		for (int32 Wave = 0; Wave < 2; ++Wave)
		{
			FMote& Ring = Add(RingShape, FVector(0.f, 0.f, -18.f), Wave ? Look.Second : Look.Main, Wave ? 0.6f : 0.42f, 8.f, Reach * (Wave ? 0.85f : 1.05f));
			Ring.bFlat = true;
		}
		Add(GlowShape, FVector::ZeroVector, Look.Main, 0.3f, 18.f, 30.f);
		const int32 Shape = ShapeOf(Look.Element);
		const int32 Number = FMath::Clamp(FMath::RoundToInt(Reach * 0.6f), 24, 60);
		for (int32 Index = 0; Index < Number; ++Index)
		{
			const float Angle = (Index + Between(-0.3f, 0.3f)) / Number * UE_TWO_PI;
			const FVector Away(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			FMote& Front = Add(Shape, Away * Reach * 0.15f + FVector(0.f, 0.f, -10.f), Index % 3 ? Look.Main : Look.Second,
				Between(0.35f, 0.55f), Between(6.f, 10.f), 2.f);
			// Fast away and dragged to a stop at about the rim.
			Front.Velocity = Away * Reach * 5.f * Between(0.8f, 1.f) + FVector(0.f, 0.f, Between(0.f, 30.f));
			Front.Drag = 5.f;
			Front.Stretch = Shape == SparkShape || Shape == FlameShape ? 2.f : 0.f;
			Front.Turn = Angle;
			Front.TurnRate = Shape == CrescentShape ? 6.f : 0.f;
		}
		break;
	}

	case EAshenSpell::Strike:
	{
		const FVector Foot = GetActorLocation() - FVector(0.f, 0.f, 70.f);
		const FVector Top = Foot + FVector(Between(-60.f, 60.f), Between(-60.f, 60.f), 520.f);
		if (Look.Element == TEXT("Lightning"))
		{
			Jag(Top, Foot, 45.f, 4.5f, 0.28f);
			Jag(FMath::Lerp(Top, Foot, 0.4f), Foot + FVector(Between(-120.f, 120.f), Between(-120.f, 120.f), 20.f), 30.f, 2.f, 0.2f);
		}
		else if (Look.Element == TEXT("Holy") || Look.Element == TEXT("Arcane"))
		{
			Jag(Top, Foot, 0.f, 7.f, 0.4f);
		}
		else
		{
			// Something falls: a head with a tail behind it.
			const float Fall = 0.22f;
			for (int32 Index = 0; Index < 9; ++Index)
			{
				const int32 Shape = ShapeOf(Look.Element);
				FMote& Drop = Add(Shape, FVector::ZeroVector, Index < 3 ? Look.Second : Look.Main, Fall + Index * 0.012f, 13.f - Index, 4.f);
				Drop.Position = Top + FVector(0.f, 0.f, Index * 22.f);
				Drop.Velocity = (Foot - Top) / (Unit * Fall);
				Drop.Drag = 0.f;
				Drop.Stretch = 2.2f;
			}
		}
		FMote& Ring = Add(RingShape, FVector(0.f, 0.f, -16.f), Look.Main, 0.45f, 5.f, 30.f);
		Ring.bFlat = true;
		Add(RayShape, FVector(0.f, 0.f, -12.f), Look.Second, 0.25f, 16.f, 26.f);
		for (int32 Index = 0; Index < 16; ++Index)
		{
			FMote& Chip = Add(SparkShape, FVector(0.f, 0.f, -16.f), Index % 2 ? Look.Main : Look.Second, Between(0.3f, 0.6f), 3.f, 0.5f);
			Chip.Velocity = Disc(1.f, true) * Between(40.f, 110.f) + FVector(0.f, 0.f, Between(40.f, 150.f));
			Chip.Stretch = 3.f;
			Chip.Gravity = 240.f;
		}
		break;
	}

	case EAshenSpell::Rise:
	{
		FMote& Ring = Add(RingShape, FVector(0.f, 0.f, -20.f), Look.Main, 0.7f, 8.f, 30.f);
		Ring.bFlat = true;
		break;
	}

	case EAshenSpell::Field:
	{
		FMote& Ring = Add(RingShape, FVector::ZeroVector, Look.Main, 0.6f, 6.f, Radius / Unit);
		Ring.bFlat = true;
		break;
	}

	case EAshenSpell::Heal:
	{
		FMote& Circle = Add(RingShape, FVector::ZeroVector, HolyGold, 0.9f, 8.f, 30.f);
		Circle.bFlat = true;
		break;
	}

	default:
		break;
	}
}

/** What a lasting spell keeps releasing. */
void AAshenSparks::Emit(float DeltaSeconds, const FVector& Moved)
{
	const float Reach = Radius / Unit;
	switch (Spell)
	{
	case EAshenSpell::FireTrail:
	{
		const FVector Back = -Moved.GetSafeNormal();
		for (int32 Index = Count(Moved.Size() / 14.f); Index > 0; --Index)
		{
			FMote& Flame = Add(FlameShape, -Moved * Between(0.f, 1.f) / Unit + Disc(2.f, false), Ember, Between(0.16f, 0.28f), Between(6.f, 9.f), 2.f);
			Flame.Velocity = Back * 90.f + FVector(0.f, 0.f, Between(-8.f, 14.f));
			Flame.Stretch = 1.8f;
		}
		Add(GlowShape, FVector::ZeroVector, Gold, 0.08f, 11.f, 9.f);
		for (int32 Index = Count(DeltaSeconds * 30.f); Index > 0; --Index)
		{
			FMote& Spark = Add(SparkShape, FVector::ZeroVector, Gold, Between(0.2f, 0.45f), 1.6f, 0.4f);
			Spark.Velocity = FVector(Between(-30.f, 30.f), Between(-30.f, 30.f), Between(-10.f, 45.f));
			Spark.Stretch = 2.5f;
			Spark.Gravity = 120.f;
		}
		break;
	}

	case EAshenSpell::BurningGround:
		for (int32 Index = Count(DeltaSeconds * (100.f + Reach * 0.5f)); Index > 0; --Index)
		{
			FMote& Flame = Add(FlameShape, Disc(Reach, FMath::FRand() < 0.3f), Ember, Between(0.35f, 0.6f), Between(6.f, 10.f), Between(2.f, 4.f));
			Flame.Velocity = FVector(Between(-8.f, 8.f), Between(-8.f, 8.f), Between(26.f, 48.f));
			Flame.Stretch = 1.6f;
		}
		for (int32 Index = Count(DeltaSeconds * 22.f); Index > 0; --Index)
		{
			FMote& Spark = Add(SparkShape, Disc(Reach, false), Gold, Between(0.6f, 1.1f), Between(1.2f, 2.f), 0.4f);
			Spark.Velocity = FVector(Between(-15.f, 15.f), Between(-15.f, 15.f), Between(30.f, 70.f));
			Spark.Stretch = 2.5f;
			Spark.Gravity = -10.f;
			Spark.Drag = 0.6f;
		}
		for (int32 Index = Count(DeltaSeconds * 5.f); Index > 0; --Index)
		{
			FMote& Puff = Add(SmokeShape, Disc(Reach, false) + FVector(0.f, 0.f, Between(30.f, 45.f)), Soot, Between(1.4f, 2.2f), Between(10.f, 16.f), Between(26.f, 36.f));
			Puff.Velocity = FVector(Between(-5.f, 5.f), Between(-5.f, 5.f), Between(12.f, 22.f));
			Puff.Alpha = 0.3f;
		}
		for (int32 Index = Count(DeltaSeconds * 5.f); Index > 0; --Index)
		{
			FMote& Heat = Add(GlowShape, FVector(0.f, 0.f, 2.f), Ember, 0.5f, Reach, Reach);
			Heat.bFlat = true;
			Heat.Alpha = 0.16f;
		}
		break;

	case EAshenSpell::ShotTrail:
	{
		// A bright core, a tail behind it, and whatever the element sheds.
		const FVector Back = -Moved.GetSafeNormal();
		Add(GlowShape, FVector::ZeroVector, Look.Main, 0.06f, 11.f, 9.f);
		Add(StarShape, FVector::ZeroVector, Look.Second, 0.05f, 6.f, 5.f);
		for (int32 Index = Count(Moved.Size() / 16.f); Index > 0; --Index)
		{
			const int32 Shape = Look.Element == TEXT("Fire") ? FlameShape : GlowShape;
			FMote& Tail = Add(Shape, -Moved * Between(0.f, 1.f) / Unit + Disc(1.5f, false), Look.Main, Between(0.14f, 0.26f), Between(5.f, 7.f), 1.f);
			Tail.Velocity = Back * 60.f + FVector(0.f, 0.f, Between(-6.f, 8.f));
			Tail.Stretch = Look.Element == TEXT("Fire") ? 1.8f : 0.f;
		}
		for (int32 Index = Count(DeltaSeconds * 26.f); Index > 0; --Index)
		{
			const int32 Shape = Look.Element == TEXT("Arcane") ? RuneShape : Look.Element == TEXT("Ice") ? HexShape
				: Look.Element == TEXT("Lightning") || Look.Element == TEXT("Fire") ? SparkShape : StarShape;
			FMote& Shed = Add(Shape, Disc(4.f, false), Look.Second, Between(0.2f, 0.45f), Between(2.f, 3.5f), 0.5f);
			Shed.Velocity = FVector(Between(-25.f, 25.f), Between(-25.f, 25.f), Between(-20.f, 30.f));
			Shed.Turn = Between(0.f, 6.f);
			Shed.Stretch = Shape == SparkShape ? 2.5f : 0.f;
		}
		break;
	}

	case EAshenSpell::Barrier:
		// Runes circling, hexagons of the ward flaring around the hero.
		for (int32 Side = 0; Side < 3; ++Side)
		{
			const float Angle = Age * 2.6f + Side * UE_TWO_PI / 3.f;
			const FVector At(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, 6.f * FMath::Sin(Age * 3.f + Side * 2.f));
			for (int32 Index = Count(DeltaSeconds * 4.f); Index > 0; --Index)
			{
				Add(RuneShape, At, Violet, 0.45f, 5.5f, 4.f);
			}
			for (int32 Index = Count(DeltaSeconds * 18.f); Index > 0; --Index)
			{
				Add(GlowShape, At, Azure, 0.5f, 2.6f, 0.5f);
			}
		}
		for (int32 Index = Count(DeltaSeconds * 7.f); Index > 0; --Index)
		{
			FMote& Plate = Add(HexShape, Disc(Reach, true) + FVector(0.f, 0.f, Between(-12.f, 18.f)), FMath::RandBool() ? Violet : Azure, Between(0.45f, 0.7f), 5.f, 7.f);
			Plate.Alpha = 0.7f;
		}
		break;

	case EAshenSpell::Heal:
		for (int32 Index = Count(DeltaSeconds * 18.f); Index > 0; --Index)
		{
			FMote& Beam = Add(SparkShape, Disc(Reach, false), HolyGold, Between(0.6f, 1.f), Between(3.f, 5.f), Between(2.f, 3.f));
			Beam.Velocity = FVector(0.f, 0.f, Between(28.f, 45.f));
			Beam.Stretch = Between(5.f, 8.f);
			Beam.Alpha = 0.6f;
			Beam.Drag = 0.f;
		}
		for (int32 Index = Count(DeltaSeconds * 40.f); Index > 0; --Index)
		{
			FMote& Mite = Add(GlowShape, Disc(Reach, false), FMath::RandBool() ? HolyGold : Pale, Between(0.8f, 1.3f), Between(2.f, 3.5f), 1.f);
			Mite.Velocity = FVector(Between(-4.f, 4.f), Between(-4.f, 4.f), Between(18.f, 40.f));
			Mite.Drag = 0.3f;
		}
		for (int32 Index = Count(DeltaSeconds * 12.f); Index > 0; --Index)
		{
			FMote& Glint = Add(StarShape, Disc(Reach, false) + FVector(0.f, 0.f, Between(5.f, 40.f)), Pale, Between(0.45f, 0.8f), Between(3.f, 5.f), 0.5f);
			Glint.Velocity = FVector(0.f, 0.f, Between(6.f, 14.f));
			Glint.Turn = Between(0.f, 6.f);
		}
		break;

	case EAshenSpell::Rise:
		// Two strands winding upward.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float Angle = Age * 7.f + Side * UE_PI;
			const float Height = -20.f + FMath::Fmod(Age * 45.f, 45.f);
			const FVector At(FMath::Cos(Angle) * 16.f, FMath::Sin(Angle) * 16.f, Height);
			for (int32 Index = Count(DeltaSeconds * 40.f); Index > 0; --Index)
			{
				Add(GlowShape, At, Look.Main, 0.45f, 4.f, 0.5f);
			}
			for (int32 Index = Count(DeltaSeconds * 7.f); Index > 0; --Index)
			{
				FMote& Sign = Add(ShapeOf(Look.Element), At, Look.Second, 0.6f, 6.f, 3.f);
				Sign.Velocity = FVector(0.f, 0.f, 18.f);
			}
		}
		break;

	case EAshenSpell::Field:
	{
		const int32 Shape = ShapeOf(Look.Element);
		// A rim that keeps its shape, and the element coming up (or down) inside it.
		for (int32 Index = Count(DeltaSeconds * 26.f); Index > 0; --Index)
		{
			FMote& Edge = Add(GlowShape, Disc(Reach, true), Look.Main, 0.6f, 4.f, 1.f);
			Edge.Velocity = FVector(0.f, 0.f, Between(6.f, 16.f));
		}
		const bool bFalls = Look.Element == TEXT("Ice") || Look.Element == TEXT("Water");
		for (int32 Index = Count(DeltaSeconds * (20.f + Reach * 0.3f)); Index > 0; --Index)
		{
			FMote& Piece = Add(Shape, Disc(Reach, false) + FVector(0.f, 0.f, bFalls ? Between(45.f, 70.f) : 0.f), FMath::RandBool() ? Look.Main : Look.Second,
				Between(0.5f, 0.9f), Between(4.f, 8.f), 1.5f);
			Piece.Velocity = FVector(Between(-6.f, 6.f), Between(-6.f, 6.f), bFalls ? Between(-80.f, -55.f) : Between(14.f, 40.f));
			Piece.Stretch = Shape == SparkShape || Shape == FlameShape ? 2.f : 0.f;
			Piece.Turn = Between(0.f, 6.f);
			Piece.TurnRate = Shape == CrescentShape ? 7.f : 0.f;
			Piece.Drag = 0.4f;
		}
		if (Look.Element == TEXT("Death") || Look.Element == TEXT("Shadow") || Look.Element == TEXT("Earth"))
		{
			for (int32 Index = Count(DeltaSeconds * 7.f); Index > 0; --Index)
			{
				FMote& Puff = Add(SmokeShape, Disc(Reach, false), Look.Main * 0.35f, Between(1.f, 1.6f), 10.f, 26.f);
				Puff.Velocity = FVector(Between(-4.f, 4.f), Between(-4.f, 4.f), Between(5.f, 12.f));
				Puff.Alpha = 0.45f;
			}
		}
		if (Look.Element == TEXT("Lightning") && FMath::FRand() < DeltaSeconds * 5.f)
		{
			const FVector At = GetActorLocation() + Disc(Reach, false) * Unit;
			Jag(At + FVector(0.f, 0.f, 160.f), At, 25.f, 2.2f, 0.18f);
		}
		for (int32 Index = Count(DeltaSeconds * 4.f); Index > 0; --Index)
		{
			FMote& Wash = Add(GlowShape, FVector::ZeroVector, Look.Main, 0.6f, Reach, Reach);
			Wash.bFlat = true;
			Wash.Alpha = 0.14f;
		}
		break;
	}

	default:
		break;
	}
}

void AAshenSparks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	const bool bEmitting = !bStopped && Age < Duration;
	const FVector Moved = GetActorLocation() - LastLocation;
	LastLocation = GetActorLocation();
	if (bFlowing)
	{
		USceneComponent* On = GetAttachParentActor() ? RootComponent.Get() : nullptr;
		for (int32 Index = Coming.Num() - 1; Index >= 0; --Index)
		{
			Coming[Index].Key -= DeltaSeconds;
			if (Coming[Index].Key <= 0.f)
			{
				if (UNiagaraComponent* Made = AshenFlow::Spawn(GetWorld(), On, GetActorLocation(), Coming[Index].Value->Layer))
				{
					Flows.Add(Made);
				}
				Coming.RemoveAtSwap(Index);
			}
		}
		Gone = bStopped || Age >= Duration ? Gone + DeltaSeconds : 0.f;
		const float Shine = !bStopped && Age < Duration ? Between(0.85f, 1.05f) : FMath::Max(0.f, 1.f - Gone / 0.4f);
		Glow->SetIntensity(Light * Shine);
		if (Gone > 3.f && Coming.IsEmpty())
		{
			Destroy();
		}
		return;
	}
	const bool bFollow = Spell == EAshenSpell::Barrier || Spell == EAshenSpell::Heal || Spell == EAshenSpell::Rise;

	for (int32 Index = Motes.Num() - 1; Index >= 0; --Index)
	{
		FMote& Mote = Motes[Index];
		Mote.Age += DeltaSeconds;
		if (Mote.Age >= Mote.Life)
		{
			Motes.RemoveAtSwap(Index);
			continue;
		}
		if (bFollow)
		{
			Mote.Position += Moved;
		}
		Mote.Velocity *= FMath::Exp(-Mote.Drag * DeltaSeconds);
		Mote.Velocity.Z -= Mote.Gravity * DeltaSeconds;
		Mote.Position += Mote.Velocity * Unit * DeltaSeconds;
		Mote.Turn += Mote.TurnRate * DeltaSeconds;
	}

	if (bEmitting && Motes.Num() < 700)
	{
		Emit(DeltaSeconds, Moved);
	}
	Draw();

	// The light flickers while the spell emits and dies down with it.
	float Fade = 0.f;
	if (bEmitting)
	{
		Fade = Between(0.8f, 1.1f);
	}
	else if (Duration <= 0.f)
	{
		Fade = FMath::Max(0.f, 1.f - Age / 0.4f);
	}
	else if (Motes.Num() > 0 && Spell != EAshenSpell::FireTrail && Spell != EAshenSpell::ShotTrail)
	{
		Fade = 0.25f;
	}
	Glow->SetIntensity(Light * Fade);

	if (!bEmitting && Motes.IsEmpty() && Age > 0.4f)
	{
		Destroy();
	}
}

void AAshenSparks::Draw()
{
	FVector Right(0.f, 1.f, 0.f);
	FVector Up(0.f, 0.f, 1.f);
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FRotationMatrix View(Camera->GetCameraRotation());
		Right = View.GetUnitAxis(EAxis::Y);
		Up = View.GetUnitAxis(EAxis::Z);
	}

	TArray<FTransform> Transforms;
	TArray<float> Data;
	Transforms.Reserve(Motes.Num());
	Data.Reserve(Motes.Num() * 8);
	for (const FMote& Mote : Motes)
	{
		const float Lived = Mote.Age / Mote.Life;
		const float Size = FMath::Lerp(Mote.StartSize, Mote.EndSize, Lived) * Unit;
		const float Fade = FMath::Min(1.f, 0.4f + Mote.Age / 0.06f) * (1.f - FMath::Pow(Lived, 1.6f));

		// The two half-axes of the quad.
		FVector X = FVector::ForwardVector;
		FVector Y = FVector::RightVector;
		float Width = Size;
		float Height = Size;
		if (!Mote.bFlat && Mote.Stretch > 0.f)
		{
			// Drawn out along the motion on screen; a flame's tip leads.
			const float Across = FVector::DotProduct(Mote.Velocity, Right);
			const float Along = FVector::DotProduct(Mote.Velocity, Up);
			Y = (Right * Across + Up * Along).GetSafeNormal(UE_SMALL_NUMBER, Up);
			X = FVector::CrossProduct(Y, FVector::CrossProduct(Right, Up)).GetSafeNormal();
			Width = Mote.Type == FlameShape ? Size : Size * 0.5f;
			Height = Size * Mote.Stretch;
		}
		else if (!Mote.bFlat)
		{
			const float Cos = FMath::Cos(Mote.Turn);
			const float Sin = FMath::Sin(Mote.Turn);
			X = Right * Cos + Up * Sin;
			Y = Up * Cos - Right * Sin;
		}
		// The plane mesh is 100 cm across, so a half-size of s centimetres is a scale of s / 50.
		Transforms.Emplace(FRotationMatrix::MakeFromXY(X, Y).ToQuat(), Mote.Position, FVector(Width / 50.f, Height / 50.f, 1.f));

		const float Additive = Mote.Type == SmokeShape ? 0.f : 1.f;
		Data.Append({ Mote.Color.R, Mote.Color.G, Mote.Color.B, Mote.Alpha * Fade,
			static_cast<float>(Mote.Type), Lived, Mote.Seed, Additive });
	}

	Quads->ClearInstances();
	Quads->AddInstances(Transforms, false, true);
	for (int32 Index = 0; Index < Transforms.Num(); ++Index)
	{
		Quads->SetCustomData(Index, MakeArrayView(&Data[Index * 8], 8), Index == Transforms.Num() - 1);
	}
}
