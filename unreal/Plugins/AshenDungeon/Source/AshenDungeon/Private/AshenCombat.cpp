#include "AshenCombat.h"

#include "AshenBossComponent.h"
#include "AshenKitComponent.h"
#include "AshenMeter.h"
#include "AshenMonster.h"
#include "AshenThreat.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

double AshenCombat::GetNumber(const AActor* Actor, const TCHAR* Name, double Fallback)
{
	if (IsValid(Actor))
	{
		if (const FNumericProperty* Property = FindFProperty<FNumericProperty>(Actor->GetClass(), Name))
		{
			const void* Address = Property->ContainerPtrToValuePtr<void>(Actor);
			return Property->IsInteger()
				? static_cast<double>(Property->GetSignedIntPropertyValue(Address))
				: Property->GetFloatingPointPropertyValue(Address);
		}
	}
	return Fallback;
}

void AshenCombat::SetNumber(AActor* Actor, const TCHAR* Name, double Value)
{
	if (IsValid(Actor))
	{
		if (const FNumericProperty* Property = FindFProperty<FNumericProperty>(Actor->GetClass(), Name))
		{
			void* Address = Property->ContainerPtrToValuePtr<void>(Actor);
			if (Property->IsInteger())
			{
				Property->SetIntPropertyValue(Address, static_cast<int64>(Value));
			}
			else
			{
				Property->SetFloatingPointPropertyValue(Address, Value);
			}
		}
	}
}

bool AshenCombat::IsAlive(const AActor* Actor)
{
	return IsValid(Actor) && GetNumber(Actor, TEXT("Current HP"), 1.0) > 0.0;
}

void AshenCombat::Hurt(AActor* Target, float Damage, AActor* Causer)
{
	if (!IsAlive(Target) || GetNumber(Target, TEXT("InvulnTimeLeft")) > 0.0)
	{
		return;
	}
	if (UAshenKitComponent* Kit = Target->FindComponentByClass<UAshenKitComponent>())
	{
		Damage = Kit->FilterDamage(Damage, Causer);
	}
	if (Damage > 0.f)
	{
		UGameplayStatics::ApplyDamage(Target, Damage, nullptr, Causer, nullptr);
	}
}

void AshenCombat::Damage(AActor* Enemy, float Amount, AActor* Causer)
{
	if (IsAlive(Enemy))
	{
		if (const UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>(); Monster && Monster->Vulnerable > 0.f)
		{
			Amount *= 1.f + Monster->VulnerableBy;
		}
		if (UAshenKitComponent* Kit = Causer ? Causer->FindComponentByClass<UAshenKitComponent>() : nullptr)
		{
			if (const UAshenMonsterComponent* Whom = Enemy->FindComponentByClass<UAshenMonsterComponent>())
			{
				Amount *= Whom->Bears(*Kit, Kit->bMagicNow);
			}
			Kit->Tally(Amount, Enemy);
		}
		if (UAshenMonsterComponent* Whom = Enemy->FindComponentByClass<UAshenMonsterComponent>())
		{
			// Whoever truly struck the blow is the one it remembers, even when the hero is answerable for it.
			AActor* Doer = AshenThreat::Doing().IsValid() ? AshenThreat::Doing().Get() : Causer;
			Whom->Anger(Doer, Amount * AshenThreat::Provokes(Doer));
		}
		UGameplayStatics::ApplyDamage(Enemy, Amount, nullptr, Causer, nullptr);
	}
}

AshenCombat::FHull AshenCombat::HullOf(const AActor* Actor)
{
	FHull Is{ FTransform::Identity, FVector::ZeroVector, FVector(34.0, 34.0, 90.0) };
	if (!Actor)
	{
		return Is;
	}
	Is.Space = FTransform(FRotator(0.f, Actor->GetActorRotation().Yaw, 0.f), Actor->GetActorLocation());
	const UAshenMonsterComponent* Look = Actor->FindComponentByClass<UAshenMonsterComponent>();
	if (Look && Look->Hull.IsValid)
	{
		const FVector Size = Actor->GetActorScale3D();
		Is.Middle = Look->Hull.GetCenter() * Size;
		Is.Half = Look->Hull.GetExtent() * Size;
		return Is;
	}
	Is.Half = FVector(Actor->GetSimpleCollisionRadius(), Actor->GetSimpleCollisionRadius(), Actor->GetSimpleCollisionHalfHeight());
	return Is;
}

FVector AshenCombat::Nearest(const AActor* Actor, const FVector& To)
{
	const FHull Is = HullOf(Actor);
	const FVector Own = Is.Space.InverseTransformPosition(To) - Is.Middle;
	return Is.Space.TransformPosition(Is.Middle + FVector(FMath::Clamp(Own.X, -Is.Half.X, Is.Half.X), FMath::Clamp(Own.Y, -Is.Half.Y, Is.Half.Y), FMath::Clamp(Own.Z, -Is.Half.Z, Is.Half.Z)));
}

float AshenCombat::Gap(const AActor* Actor, const FVector& From)
{
	return FVector::Dist2D(Nearest(Actor, From), From);
}

float AshenCombat::Miss(const AActor* Actor, const FVector& From, const FVector& To)
{
	const FHull Is = HullOf(Actor);
	const FVector A = Is.Space.InverseTransformPosition(From) - Is.Middle, B = Is.Space.InverseTransformPosition(To) - Is.Middle;
	if (FMath::LineBoxIntersection(FBox(-Is.Half, Is.Half), A, B, B - A))
	{
		return 0.f;
	}
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist(A, B) / 18.0), 1, 40);
	double Least = MAX_dbl;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const FVector At = FMath::Lerp(A, B, double(Step) / Steps).GetAbs() - Is.Half;
		Least = FMath::Min(Least, FVector(FMath::Max(At.X, 0.0), FMath::Max(At.Y, 0.0), FMath::Max(At.Z, 0.0)).Size());
	}
	return Least;
}

bool AshenCombat::Before(const AActor* Hero, const AActor* Body, float Degrees)
{
	const FHull Is = HullOf(Body);
	const FVector Here = Hero->GetActorLocation(), Ahead = Hero->GetActorForwardVector().GetSafeNormal2D();
	const double Narrowest = FMath::Cos(FMath::DegreesToRadians(Degrees));
	const auto Sees = [&](const FVector& At) { const FVector Way = At - Here; return Way.Size2D() < 20.0 || FVector::DotProduct(Ahead, Way.GetSafeNormal2D()) >= Narrowest; };
	if (Sees(Is.Space.TransformPosition(Is.Middle)) || Sees(Nearest(Body, Here)))
	{
		return true;
	}
	// Any corner will do, or straight ahead passing through it.
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		if (Sees(Is.Space.TransformPosition(Is.Middle + FVector(Corner & 1 ? Is.Half.X : -Is.Half.X, Corner & 2 ? Is.Half.Y : -Is.Half.Y, 0.0) * 0.9)))
		{
			return true;
		}
	}
	return Miss(Body, Here, Here + Ahead * (Gap(Body, Here) + 120.0)) <= 0.f;
}

float AshenCombat::Girth(const AActor* Actor)
{
	return Actor ? FMath::Max(0.f, Actor->GetSimpleCollisionRadius() - 75.f) : 0.f;
}

TArray<ACharacter*> AshenCombat::EnemiesNear(const AActor* Hero, const FVector& Centre, float Radius)
{
	TArray<ACharacter*> Found;
	if (!Hero)
	{
		return Found;
	}
	for (TActorIterator<ACharacter> It(Hero->GetWorld()); It; ++It)
	{
		ACharacter* Other = *It;
		if (Other != Hero && !Other->IsPlayerControlled() && !Other->ActorHasTag(TEXT("AshenAlly")) && IsAlive(Other)
			&& (Radius <= 0.f || (Gap(Other, Centre) <= FMath::Max(Radius - 32.f, 14.f)
				// What is on the wing is not to be reached from the ground, except from far off.
				&& (Radius > 700.f || Nearest(Other, Centre).Z - Centre.Z < 230.0))))
		{
			Found.Add(Other);
		}
	}
	return Found;
}

float AshenCombat::WeightOf(const AActor* Actor)
{
	if (!Actor)
	{
		return 90.f;
	}
	if (const UAshenKitComponent* Kit = Actor->FindComponentByClass<UAshenKitComponent>())
	{
		return Kit->Weight();
	}
	const UAshenMonsterComponent* Look = Actor->FindComponentByClass<UAshenMonsterComponent>();
	if (!Look)
	{
		return 90.f;
	}
	static const TMap<FName, float> Weights = { { TEXT("bat"), 9.f }, { TEXT("wraith"), 30.f }, { TEXT("imp"), 38.f }, { TEXT("goblin"), 45.f }, { TEXT("skeleton"), 45.f }, { TEXT("spider"), 60.f }, { TEXT("wolf"), 62.f }, { TEXT("slime"), 70.f },
		{ TEXT("cultist"), 76.f }, { TEXT("orc"), 135.f }, { TEXT("crab"), 170.f }, { TEXT("bear"), 330.f }, { TEXT("croc"), 360.f }, { TEXT("minotaur"), 390.f }, { TEXT("gobtaur"), 420.f }, { TEXT("golem"), 950.f }, { TEXT("dragon"), 1600.f },
		{ TEXT("raid"), 9000.f }, { TEXT("anchor"), 100000.f }, { TEXT("hatchling"), 55.f }, { TEXT("sunspawn"), 60.f } };
	const float* Own = Weights.Find(Look->Race);
	const bool bBoss = Actor->FindComponentByClass<UAshenBossComponent>() != nullptr;
	return (Own ? *Own : 90.f) * (bBoss ? 2.8f : Look->bLeads ? 1.9f : Look->Role == TEXT("brute") ? 1.5f : 1.f);
}

void AshenCombat::Shove(AActor* Target, const FVector& Way, float Speed)
{
	ACharacter* Who = Cast<ACharacter>(Target);
	if (!Who || Speed <= 0.f)
	{
		return;
	}
	const float Weight = WeightOf(Who), Given = FMath::Min(Speed * FMath::Pow(90.f / FMath::Max(Weight, 5.f), 0.75f), 900.f);
	if (Given < 25.f)
	{
		return;
	}
	const FVector Along = Way.GetSafeNormal2D() * Given;
	if (UAshenMonsterComponent* Look = Who->FindComponentByClass<UAshenMonsterComponent>())
	{
		Look->Shoved = Along;
		if (Given > 620.f && Weight < 80.f)
		{
			// Struck clean off its feet: a short, low flight, and never a second one in the air.
			if (!Who->GetCharacterMovement()->IsFalling())
			{
				Who->LaunchCharacter(Along * 0.7f + FVector(0.f, 0.f, 170.f), true, true);
			}
			Look->Shoved = FVector::ZeroVector;
		}
	}
	else if (UAshenKitComponent* Kit = Who->FindComponentByClass<UAshenKitComponent>())
	{
		Kit->Jolt(Along);
	}
}

float AshenCombat::ShoveFrom(AActor* Attacker, AActor* Hero, float Swing)
{
	if (!Attacker || !Hero)
	{
		return 0.f;
	}
	// What is no heavier than the one it strikes moves them not at all; a bear drives them back, and a golem more.
	const float Ratio = WeightOf(Attacker) / FMath::Max(WeightOf(Hero), 30.f);
	// Arrows and bolts carry little of the weight of whoever sent them.
	const bool bFromAfar = FVector::Dist2D(Attacker->GetActorLocation(), Hero->GetActorLocation()) > 340.f + Attacker->GetSimpleCollisionRadius();
	const float Speed = FMath::Clamp(135.f * (FMath::Pow(Ratio, 0.85f) - 0.8f) * FMath::Clamp(Swing, 0.7f, 1.7f) * (bFromAfar ? 0.25f : 1.f), 0.f, 640.f);
	if (UAshenKitComponent* Kit = Hero->FindComponentByClass<UAshenKitComponent>(); Kit && Speed >= 25.f)
	{
		Kit->Jolt((Hero->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D() * Speed);
	}
	return Speed;
}

void AshenCombat::Tint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Mesh && Base)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Mesh);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, Material);
	}
}
