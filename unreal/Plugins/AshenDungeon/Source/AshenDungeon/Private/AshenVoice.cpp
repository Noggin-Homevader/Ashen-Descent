#include "AshenVoice.h"

#include "AshenFloor.h"
#include "AshenRaid.h"
#include "AshenTown.h"
#include "AshenCourt.h"
#include "AshenShop.h"
#include "AshenUiOptions.h"
#include "AshenWild.h"
#include "AshenZone.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	USoundWave* Find(const FString& Name)
	{
		return LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Audio/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** One of a sound's takes, and never the same one twice running. */
	USoundWave* Take(const FString& Name)
	{
		struct FTakes { TArray<TStrongObjectPtr<USoundWave>> All; int32 Was = INDEX_NONE; };
		static TMap<FString, FTakes> Known;
		FTakes* Mine = Known.Find(Name);
		if (!Mine)
		{
			Mine = &Known.Add(Name);
			if (USoundWave* Only = Find(Name))
			{
				Mine->All.Emplace(Only);
			}
			else
			{
				for (int32 Index = 0; Index < 6; ++Index)
				{
					USoundWave* One = Find(Name + FString::FromInt(Index));
					if (!One)
					{
						break;
					}
					Mine->All.Emplace(One);
				}
			}
			if (Mine->All.IsEmpty())
			{
				UE_LOG(LogTemp, Warning, TEXT("Ashen: there is no sound called %s"), *Name);
			}
		}
		if (Mine->All.IsEmpty())
		{
			return nullptr;
		}
		int32 Pick = FMath::RandHelper(Mine->All.Num());
		Pick = Pick == Mine->Was ? (Pick + 1) % Mine->All.Num() : Pick;
		Mine->Was = Pick;
		return Mine->All[Pick].Get();
	}

	TArray<FString> Lately;
	void Note(const FString& Name)
	{
		Lately.Add(Name);
		if (Lately.Num() > 60)
		{
			Lately.RemoveAt(0);
		}
	}

	bool Again(const FString& Name, double Gap)
	{
		static TMap<FString, double> Last;
		double& When = Last.FindOrAdd(Name);
		const double Now = FPlatformTime::Seconds();
		if (Now - When < Gap)
		{
			return true;
		}
		When = Now;
		return false;
	}

	/** Whether there is room for one more of what goes on in the world just now. */
	bool Crowded()
	{
		static TArray<double> Times;
		const double Now = FPlatformTime::Seconds();
		Times.RemoveAll([Now](double When) { return Now - When > 0.14 || When > Now; });
		if (Times.Num() >= 5)
		{
			return true;
		}
		Times.Add(Now);
		return false;
	}

	USoundAttenuation* Fading(float Near, float Reach)
	{
		static TMap<int32, TStrongObjectPtr<USoundAttenuation>> Kept;
		TStrongObjectPtr<USoundAttenuation>& Mine = Kept.FindOrAdd(FMath::RoundToInt(Near) * 100000 + FMath::RoundToInt(Reach));
		if (!Mine.IsValid())
		{
			Mine.Reset(NewObject<USoundAttenuation>());
			Mine->Attenuation.bAttenuate = true;
			Mine->Attenuation.bSpatialize = true;
			Mine->Attenuation.AttenuationShapeExtents = FVector(Near);
			Mine->Attenuation.FalloffDistance = Reach;
			Mine->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
			// What is far off loses its edge.
			Mine->Attenuation.bAttenuateWithLPF = true;
			Mine->Attenuation.LPFRadiusMin = Near;
			Mine->Attenuation.LPFRadiusMax = Near + Reach;
			Mine->Attenuation.LPFFrequencyAtMin = 20000.f;
			Mine->Attenuation.LPFFrequencyAtMax = 2500.f;
		}
		return Mine.Get();
	}

	/** Something that plays on under the rest and gives way softly to the next. */
	struct FBed
	{
		TWeakObjectPtr<UAudioComponent> Playing;
		FString Name;
		float At = -1.f;

		void Keep(const UObject* World, const FString& Want, float Volume)
		{
			if (Playing.IsValid() && Name == Want && Playing->GetWorld() == World->GetWorld())
			{
				if (!FMath::IsNearlyEqual(At, Volume))
				{
					At = Volume;
					Playing->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
				}
				return;
			}
			if (Playing.IsValid())
			{
				Playing->FadeOut(2.f, 0.f);
			}
			Playing = nullptr;
			Name = Want;
			At = Volume;
			if (USoundWave* Wave = Find(Want))
			{
				Playing = UGameplayStatics::SpawnSound2D(World, Wave, FMath::Max(Volume, 0.001f), 1.f, 0.f, nullptr, false, false);
				if (Playing.IsValid())
				{
					Playing->FadeIn(2.5f, 1.f);
					Playing->bIsUISound = true;
				}
			}
		}
	};
	FBed Tune, Weather;
}

void AshenVoice::Play(const UObject* World, const FString& Name, float Volume)
{
	Volume *= AshenUi::Loud();
	if (Volume <= 0.01f || !World || Again(Name, 0.05))
	{
		return;
	}
	if (USoundWave* Wave = Take(Name))
	{
		// No two blows sound quite alike.
		Note(Name);
		UGameplayStatics::PlaySound2D(World, Wave, Volume, FMath::FRandRange(0.94f, 1.07f));
	}
}

void AshenVoice::PlayAt(const UObject* World, const FString& Name, const FVector& At, float Volume)
{
	Volume *= AshenUi::Loud();
	if (Volume <= 0.01f || !World || Again(Name, 0.07) || Crowded())
	{
		return;
	}
	if (USoundWave* Wave = Take(Name))
	{
		Note(Name);
		UGameplayStatics::PlaySoundAtLocation(World, Wave, At, FRotator::ZeroRotator, Volume, FMath::FRandRange(0.92f, 1.08f), 0.f, Fading(420.f, 2400.f));
	}
}

void AshenVoice::Music(const UObject* World, const TCHAR* Name)
{
	Tune.Keep(World, FString(TEXT("mus_")) + Name, AshenUi::Tune() * 0.5f);
}

void AshenVoice::Air(const UObject* World, const TCHAR* Name)
{
	Weather.Keep(World, FString(TEXT("amb_")) + Name, AshenUi::Around() * 0.8f);
}

UAudioComponent* AshenVoice::Loop(USceneComponent* On, const FString& Name, const FVector& At, float Volume, float Reach)
{
	USoundWave* Wave = On ? Find(Name) : nullptr;
	if (!Wave)
	{
		return nullptr;
	}
	UAudioComponent* Made = UGameplayStatics::SpawnSoundAttached(Wave, On, NAME_None, At, EAttachLocation::KeepWorldPosition, true, FMath::Max(Volume * AshenUi::Around(), 0.001f), FMath::FRandRange(0.95f, 1.05f), FMath::FRandRange(0.f, 4.f), Fading(220.f, Reach), nullptr, false);
	return Made;
}

FString AshenVoice::Heard()
{
	return FString::Join(Lately, TEXT(" "));
}

FName FAshenTread::Under(const AActor* Who)
{
	UWorld* World = Who ? Who->GetWorld() : nullptr;
	if (!World)
	{
		return TEXT("stone");
	}
	const FVector Feet = Who->GetActorLocation() - FVector(0.0, 0.0, Who->GetSimpleCollisionHalfHeight());
	double Level = 0.0;
	if (AshenWaters::At(World, Feet + FVector(0.0, 0.0, 30.0), Level) && Level > Feet.Z - 2.0)
	{
		return TEXT("water");
	}
	static TWeakObjectPtr<UWorld> Known;
	static TWeakObjectPtr<AActor> Place;
	if (Known != World || !Place.IsValid())
	{
		Known = World;
		Place = nullptr;
		for (TActorIterator<AActor> Each(World); Each && !Place.IsValid(); ++Each)
		{
			if (Each->IsA<AAshenTown>() || Each->IsA<AAshenFloor>() || Each->IsA<AAshenRaid>())
			{
				Place = *Each;
			}
		}
	}
	if (const AAshenTown* Town = Cast<AAshenTown>(Place.Get()))
	{
		return Town->IsHidden() ? FName(TEXT("wood")) : Town->Footing(Feet);
	}
	if (const AAshenFloor* Floor = Cast<AAshenFloor>(Place.Get()))
	{
		if (const FAshenWild* Wild = FAshenWild::Of(Floor->FloorNumber))
		{
			using ELie = FAshenWild::ELie;
			if (Wild->bPeak)
			{
				return Floor->Footing(Feet);
			}
			return Wild->Lie == ELie::Moor ? TEXT("grass") : Wild->Lie == ELie::Dunes ? TEXT("sand") : Wild->Lie == ELie::Snow ? TEXT("snow") : TEXT("dirt");
		}
		const FAshenZone& Zone = FAshenZone::Of(Floor->FloorNumber);
		return Zone.Weather == FAshenZone::EWeather::Snow ? TEXT("ice") : Zone.Walls == FAshenZone::EWall::Forest ? TEXT("grass") : Zone.Walls == FAshenZone::EWall::Rock || Zone.Walls == FAshenZone::EWall::Basalt ? TEXT("rock") : TEXT("stone");
	}
	if (const AAshenRaid* Field = Cast<AAshenRaid>(Place.Get()))
	{
		const FString Key = Field->GetKey().ToString();
		return Key == TEXT("skarn") ? TEXT("grass") : Key == TEXT("ash") ? TEXT("sand") : Key == TEXT("vhool") ? TEXT("dirt") : Key == TEXT("hrim") ? TEXT("ice") : TEXT("snow");
	}
	return TEXT("stone");
}

void FAshenTread::Walk(ACharacter* Who, const TArray<FString>& Wearing, float DeltaTime)
{
	const USkeletalMeshComponent* Mesh = Who->GetMesh();
	const float Loud = AshenUi::Loud() > 0.f ? AshenUi::Steps() : 0.f;
	const bool bFalls = Who->GetCharacterMovement()->IsFalling();
	const double Speed = Who->GetVelocity().Size2D();
	Since += DeltaTime;
	auto Kit = [&Wearing](std::initializer_list<const TCHAR*> Names)
	{
		return Wearing.ContainsByPredicate([&Names](const FString& Piece)
		{
			for (const TCHAR* Name : Names)
			{
				if (Piece.StartsWith(Name))
				{
					return true;
				}
			}
			return false;
		});
	};
	// The heaviest thing on the body is what is heard of it.
	const bool bPlate = Kit({ TEXT("aplate"), TEXT("awplate"), TEXT("aheavy") }), bMail = !bPlate && Kit({ TEXT("amail"), TEXT("ascale") });
	const bool bLeather = !bPlate && !bMail && Kit({ TEXT("aleath"), TEXT("awhide"), TEXT("awgamb") });
	const TCHAR* Suit = bPlate ? TEXT("gear_plate") : bMail ? TEXT("gear_mail") : bLeather ? TEXT("gear_leather") : TEXT("gear_cloth");
	const bool bSteel = Kit({ TEXT("afsabaton"), TEXT("algreave") }), bSoft = Kit({ TEXT("afslipper") });
	auto Step = [&](float Hard)
	{
		const FName Ground = Under(Who);
		const FVector Feet = Who->GetActorLocation() - FVector(0.0, 0.0, Who->GetSimpleCollisionHalfHeight());
		AshenVoice::PlayAt(Who, TEXT("step_") + Ground.ToString(), Feet, 0.30f * Hard * Loud * (bSoft ? 0.55f : bSteel ? 1.05f : 0.9f));
		if (bSteel && Ground != TEXT("snow") && Ground != TEXT("water"))
		{
			AshenVoice::PlayAt(Who, TEXT("shoe_plate"), Feet, (Ground == TEXT("stone") || Ground == TEXT("rock") || Ground == TEXT("ice") ? 0.13f : 0.07f) * Hard * Loud);
		}
		AshenVoice::PlayAt(Who, Suit, Feet + FVector(0.0, 0.0, 90.0), (bPlate ? 0.13f : bMail ? 0.12f : bLeather ? 0.10f : 0.08f) * Hard * Loud);
	};
	if (bFalls)
	{
		bAir = true;
		return;
	}
	if (bAir)
	{
		bAir = false;
		Since = 0.f;
		AshenVoice::PlayAt(Who, TEXT("land_soft"), Who->GetActorLocation(), 0.26f * Loud);
		Step(1.2f);
		return;
	}
	const float Hard = FMath::GetMappedRangeValueClamped(FVector2D(120.0, 520.0), FVector2D(0.55, 1.0), Speed);
	bool bFell = false;
	static const FName Bones[] = { TEXT("foot_l"), TEXT("foot_r") };
	for (int32 Foot = 0; Foot < 2 && Mesh; ++Foot)
	{
		// A foot lands when it has come well down from where it was carried and goes no lower.
		const double Now = Mesh->GetSocketTransform(Bones[Foot], RTS_Component).GetLocation().Z;
		High[Foot] = FMath::Max(High[Foot], Now);
		if (High[Foot] - Now > 5.0 && Now >= Last[Foot] - 0.35 && Last[Foot] <= Low[Foot] + 2.5)
		{
			bFell |= Speed > 45.0;
			High[Foot] = Now;
		}
		Low[Foot] = Low[Foot] == 0.0 ? Now : FMath::Min(Low[Foot] + DeltaTime * 1.5, Now);
		Last[Foot] = Now;
	}
	// Whatever the legs are doing, somebody going this fast has put a foot down by now.
	bFell |= Speed > 80.0 && Since > FMath::GetMappedRangeValueClamped(FVector2D(100.0, 520.0), FVector2D(0.78, 0.42), Speed);
	if (bFell && Since > 0.17f)
	{
		Since = 0.f;
		Step(Hard);
	}
}

void FAshenTread::Pace(const AActor* Who, double Speed, float Stride, float Heavy, float Volume, float DeltaTime, bool bQuiet)
{
	Gone += Speed * DeltaTime;
	if (Speed < 30.0 || Gone < Stride)
	{
		return;
	}
	Gone = 0.f;
	const float Loud = AshenUi::Loud() > 0.f ? AshenUi::Steps() : 0.f;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(Who, 0);
	if (bQuiet || Loud <= 0.f || !Player || FVector::Dist(Player->GetActorLocation(), Who->GetActorLocation()) > 1900.0)
	{
		return;
	}
	const FVector Feet = Who->GetActorLocation() - FVector(0.0, 0.0, Who->GetSimpleCollisionHalfHeight());
	AshenVoice::PlayAt(Who, TEXT("step_") + Under(Who).ToString(), Feet, Volume * Loud);
	if (Heavy > 1.6f)
	{
		AshenVoice::PlayAt(Who, TEXT("land_soft"), Feet, FMath::Min(Volume * Heavy * 0.45f, 0.9f) * Loud);
	}
}
