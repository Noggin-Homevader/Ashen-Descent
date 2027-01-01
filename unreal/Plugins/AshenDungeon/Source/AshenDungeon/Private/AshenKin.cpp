#include "AshenKin.h"

#include "AshenCombat.h"
#include "AshenKitComponent.h"
#include "AshenMeter.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FAshenKin Kins[] = {
		{ TEXT("wolf"), TEXT("Fire"), { TEXT("Cinderfang"), TEXT("Emberjaw Alpha") }, TEXT("FF9A2A"), TEXT("burn"), 1.05f, 1.1f, 1.05f, nullptr },
		{ TEXT("wolf"), TEXT("Ice"), { TEXT("Rimefang"), TEXT("Frostmaw Alpha") }, TEXT("8AE0FF"), TEXT("chill"), 1.15f, .95f, .92f, nullptr },
		{ TEXT("wolf"), TEXT("Lightning"), { TEXT("Thunderpaw"), TEXT("Stormcaller Warg") }, TEXT("FFE85A"), TEXT("shock"), .9f, 1.1f, 1.15f, nullptr },
		{ TEXT("wolf"), TEXT("Nature"), { TEXT("Bogstalker"), TEXT("Blightmaw") }, TEXT("A8FF4A"), TEXT("poison"), .95f, .9f, 1.f, nullptr },
		{ TEXT("wolf"), TEXT("Shadow"), { TEXT("Duskhowler"), TEXT("Gloomfang Alpha") }, TEXT("C070FF"), TEXT("drain"), 1.f, 1.05f, 1.08f, nullptr },
		{ TEXT("spider"), TEXT("Fire"), { TEXT("Ember Widow"), TEXT("Magma Weaver") }, TEXT("FF9A2A"), TEXT("burn"), 1.05f, 1.1f, 1.05f, nullptr },
		{ TEXT("spider"), TEXT("Ice"), { TEXT("Frost Recluse"), TEXT("Rime Weaver") }, TEXT("9AE8FF"), TEXT("chill"), 1.15f, .95f, .92f, nullptr },
		{ TEXT("spider"), TEXT("Lightning"), { TEXT("Static Skitter"), TEXT("Arc Weaver") }, TEXT("FFE85A"), TEXT("shock"), .9f, 1.1f, 1.15f, nullptr },
		{ TEXT("spider"), TEXT("Shadow"), { TEXT("Gloomcrawler"), TEXT("Dusk Weaver") }, TEXT("C070FF"), TEXT("drain"), 1.f, 1.05f, 1.08f, nullptr },
		{ TEXT("bat"), TEXT("Fire"), { TEXT("Cinderwing"), TEXT("Blazewing") }, TEXT("FFB02A"), TEXT("burn"), 1.05f, 1.1f, 1.05f, nullptr },
		{ TEXT("bat"), TEXT("Ice"), { TEXT("Rimewing"), TEXT("Frostscreech") }, TEXT("9AE8FF"), TEXT("chill"), 1.15f, .95f, .92f, nullptr },
		{ TEXT("bat"), TEXT("Lightning"), { TEXT("Sparkwing"), TEXT("Thunderwing") }, TEXT("FFE85A"), TEXT("shock"), .9f, 1.1f, 1.15f, nullptr },
		{ TEXT("bat"), TEXT("Nature"), { TEXT("Rotwing"), TEXT("Blightbat") }, TEXT("B0FF50"), TEXT("poison"), .95f, .9f, 1.f, nullptr },
		{ TEXT("slime"), TEXT("Fire"), { TEXT("Magma Ooze"), TEXT("Molten Slag") }, TEXT("FF6A1A"), TEXT("burn"), 1.05f, 1.1f, 1.05f, nullptr },
		{ TEXT("slime"), TEXT("Ice"), { TEXT("Frost Jelly"), TEXT("Rime Gel") }, TEXT("8AD8F8"), TEXT("chill"), 1.15f, .95f, .92f, nullptr },
		{ TEXT("slime"), TEXT("Lightning"), { TEXT("Spark Jelly"), TEXT("Static Gel") }, TEXT("F0E040"), TEXT("shock"), .9f, 1.1f, 1.15f, nullptr },
		{ TEXT("slime"), TEXT("Nature"), { TEXT("Toxic Ooze"), TEXT("Corrosive Gel") }, TEXT("8AFF3A"), TEXT("poison"), .95f, .9f, 1.f, nullptr },
		{ TEXT("golem"), TEXT("Fire"), { TEXT("Fire Elemental"), TEXT("Magma Elemental") }, TEXT("FF7A1C"), TEXT("burn"), 1.05f, 1.12f, 1.f, TEXT("efire") },
		{ TEXT("golem"), TEXT("Ice"), { TEXT("Ice Elemental"), TEXT("Glacier Elemental") }, TEXT("A8E6FF"), TEXT("chill"), 1.15f, .95f, .92f, TEXT("eice") },
		{ TEXT("golem"), TEXT("Water"), { TEXT("Water Elemental"), TEXT("Tidal Elemental") }, TEXT("8FE6FF"), TEXT("chill"), 1.12f, .95f, .95f, TEXT("ewater") },
		{ TEXT("golem"), TEXT("Lightning"), { TEXT("Storm Elemental"), TEXT("Thunderhead") }, TEXT("FFE978"), TEXT("shock"), .9f, 1.1f, 1.15f, TEXT("estorm") },
		{ TEXT("golem"), TEXT("Wind"), { TEXT("Wind Elemental"), TEXT("Gale Elemental") }, TEXT("C8FFEA"), TEXT("shock"), .9f, 1.f, 1.2f, TEXT("ewind") },
		{ TEXT("golem"), TEXT("Earth"), { TEXT("Earth Elemental"), TEXT("Runestone Elemental") }, TEXT("63FF62"), TEXT("drain"), 1.15f, 1.05f, .95f, TEXT("estone") } };

	bool Speaks(const FString& Place, const TCHAR* Words)
	{
		TArray<FString> Each;
		FString(Words).ParseIntoArray(Each, TEXT(" "));
		return Each.ContainsByPredicate([&Place](const FString& Word) { return Place.Contains(Word); });
	}
}

const FAshenKin* FAshenKin::Pick(FName Race, int32 Floor, const FString& Place)
{
	const bool bGolem = Race == TEXT("golem");
	if (FMath::FRand() >= (bGolem ? FMath::Min(0.55f, 0.12f + Floor * 0.04f) : FMath::Min(0.6f, 0.1f + Floor * 0.045f)))
	{
		return nullptr;
	}
	TArray<TPair<const FAshenKin*, float>> Lots;
	float Sum = 0.f;
	for (const FAshenKin& Each : Kins)
	{
		if (Race == Each.Race)
		{
			// The forge breeds fire, the flooded halls water, the groves earth, the caverns ice.
			const float Odds = 1.f + (Each.Element == TEXT("Fire") && Speaks(Place, TEXT("Forge Ember Cinder Lava Ash")) ? 4.f : 0.f) + (Each.Element == TEXT("Water") && Speaks(Place, TEXT("Flood Grotto Sunken Catacomb Marsh")) ? 4.f : 0.f)
				+ (Each.Element == TEXT("Ice") && Speaks(Place, TEXT("Crystal Frost Snow Pass")) ? 3.f : 0.f) + ((Each.Element == TEXT("Earth") || Each.Element == TEXT("Nature")) && Speaks(Place, TEXT("Overgrown Wild wood Marsh Mire")) ? 2.f : 0.f);
			Lots.Add({ &Each, Odds });
			Sum += Odds;
		}
	}
	float Throw = FMath::FRand() * Sum;
	for (const TPair<const FAshenKin*, float>& Each : Lots)
	{
		Throw -= Each.Value;
		if (Throw <= 0.f)
		{
			return Each.Key;
		}
	}
	return nullptr;
}

const FAshenKin* FAshenKin::Named(const FString& Name)
{
	for (const FAshenKin& Each : Kins)
	{
		if (Name == Each.Names[0])
		{
			return &Each;
		}
	}
	return nullptr;
}

TArray<const FAshenKin*> FAshenKin::OfRace(FName Race)
{
	TArray<const FAshenKin*> Out;
	for (const FAshenKin& Each : Kins)
	{
		if (Race == Each.Race)
		{
			Out.Add(&Each);
		}
	}
	return Out;
}

FLinearColor FAshenKin::Dye() const
{
	return Element == TEXT("Fire") ? FLinearColor(1.75f, .72f, .42f) : Element == TEXT("Ice") ? FLinearColor(1.35f, 1.85f, 2.25f) : Element == TEXT("Lightning") ? FLinearColor(.95f, .95f, 1.5f)
		: Element == TEXT("Nature") ? FLinearColor(.85f, 1.35f, .5f) : FLinearColor(.55f, .4f, .95f);
}

FLinearColor FAshenKin::Glow() const
{
	return FLinearColor(FColor::FromHex(Light));
}

void FAshenKin::Touch(UAshenKitComponent& Kit, float Damage, AActor* From) const
{
	const FName What(Effect);
	AActor* Hero = Kit.GetOwner();
	const FAshenLook Look = FAshenLook::Of(Element);
	AAshenSparks::Play(Hero->GetWorld(), Hero->GetActorLocation(), EAshenSpell::HitSpark, 0.f, 0.f, nullptr, &Look);
	if (What == TEXT("burn"))
	{
		Kit.Afflict(What, Damage * 0.2f, 3.f);
	}
	else if (What == TEXT("poison"))
	{
		Kit.Afflict(What, Damage * 0.12f, 5.f);
	}
	else if (What == TEXT("chill"))
	{
		Kit.Drag(1.4f);
	}
	else if (What == TEXT("shock"))
	{
		Kit.Drag(0.45f);
		Kit.Sting(Damage * 0.2f);
	}
	else if (From)
	{
		const double Most = AshenCombat::GetNumber(From, TEXT("Max HP"), 1.0);
		AshenCombat::SetNumber(From, TEXT("Current HP"), FMath::Min(AshenCombat::GetNumber(From, TEXT("Current HP")) + Most * 0.04, Most));
		FAshenMeter::Of().Word(From->GetActorLocation() + FVector(0.f, 0.f, 90.f), TEXT("Drain"), Glow(), Hero->GetWorld()->GetTimeSeconds());
	}
}

UMaterialInstanceDynamic* AshenGel::Paint(UObject* Owner, const FLinearColor& Colour, float Thick)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_Gel.M_Gel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base)
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow"));
	}
	UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Owner);
	Own->SetVectorParameterValue(TEXT("Gel"), Colour);
	Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour);
	Own->SetScalarParameterValue(TEXT("Thick"), Thick);
	return Own;
}

UStaticMesh* AshenGel::Piece(const TCHAR* Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Monsters/slime/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

AAshenAcid::AAshenAcid()
{
	PrimaryActorTick.bCanEverTick = true;
	Pool = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pool"));
	RootComponent = Pool;
	Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pool->SetCanEverAffectNavigation(false);
	Pool->SetCastShadow(false);
}

void AAshenAcid::Spill(UWorld* World, const FVector& Ground, float InRadius, float InHarm, const FLinearColor& Colour)
{
	AAshenAcid* Made = World ? World->SpawnActor<AAshenAcid>(Ground + FVector(0.0, 0.0, 2.0), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f)) : nullptr;
	if (Made)
	{
		Made->Radius = InRadius;
		Made->Harm = InHarm;
		Made->Hue = Colour;
		Made->Pool->SetStaticMesh(AshenGel::Piece(TEXT("sl_pool")));
		Made->Pool->SetMaterial(0, AshenGel::Paint(Made, Colour, 1.5f));
		Made->SetActorScale3D(FVector(0.01f));
		Made->SetLifeSpan(4.7f);
	}
}

void AAshenAcid::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Open = FMath::Clamp(Age / 0.16f, 0.f, 1.f) * FMath::Clamp((4.7f - Age) / 0.8f, 0.f, 1.f), Wide = Radius / 80.f * Open * (1.f + 0.03f * FMath::Sin(Age * 5.f));
	SetActorScale3D(FVector(FMath::Max(Wide, 0.01f), FMath::Max(Wide, 0.01f), FMath::Max(Open * 1.3f, 0.01f)));
	UntilBite -= DeltaSeconds;
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr;
	if (UntilBite <= 0.f && Kit)
	{
		UntilBite = 0.6f;
		const FVector Off = Hero->GetActorLocation() - GetActorLocation();
		if (Age < 4.2f && Off.Size2D() < Radius * 0.95f && FMath::Abs(Off.Z) < 170.0)
		{
			Kit->Drag(0.8f);
			Kit->Afflict(TEXT("acid"), Harm, 1.2f);
		}
	}
}
