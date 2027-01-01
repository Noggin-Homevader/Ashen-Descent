#include "AshenKitComponent.h"

#include "AshenCombat.h"
#include "AshenCourt.h"
#include "AshenFloor.h"
#include "AshenHeroBody.h"
#include "AshenMoves.h"
#include "AshenSave.h"
#include "AshenShop.h"
#include "AshenSparks.h"
#include "AshenTown.h"
#include "AshenUiOptions.h"
#include "AshenVoice.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// Work of the hands: the tool in the grip, the knocks as it lands, and Ashen Descent's fishing.

namespace
{
	constexpr int32 LineParts = 18;

	UStaticMesh* Crafted(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

AAshenCourt* UAshenKitComponent::Court() const
{
	return Cast<AAshenCourt>(UGameplayStatics::GetActorOfClass(this, AAshenCourt::StaticClass()));
}

void UAshenKitComponent::TakeTool(const TCHAR* Model)
{
	PutToolBy();
	USceneComponent* Grip = HeroBody ? HeroBody->Grip(TEXT("HandGrip_R")) : nullptr;
	UStaticMesh* Mesh = Crafted(Model);
	if (!Grip || !Mesh)
	{
		return;
	}
	// The weapon is put aside while the tool is in hand.
	for (UStaticMeshComponent* Piece : WeaponPieces)
	{
		if (Piece)
		{
			Piece->SetVisibility(false, true);
		}
	}
	for (UStaticMeshComponent* Piece : ShieldPieces)
	{
		if (Piece)
		{
			Piece->SetVisibility(false, true);
		}
	}
	Tool = NewObject<UStaticMeshComponent>(GetOwner());
	Tool->SetStaticMesh(Mesh);
	Tool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tool->SetCanEverAffectNavigation(false);
	Tool->SetupAttachment(Grip);
	Tool->RegisterComponent();
	UntilKnock = 0.6f;
}

void UAshenKitComponent::PutToolBy()
{
	if (Tool)
	{
		Tool->DestroyComponent();
		Tool = nullptr;
		for (UStaticMeshComponent* Piece : WeaponPieces)
		{
			if (Piece)
			{
				Piece->SetVisibility(true, true);
			}
		}
		for (UStaticMeshComponent* Piece : ShieldPieces)
		{
			if (Piece)
			{
				Piece->SetVisibility(true, true);
			}
		}
	}
	if (Float)
	{
		Float->DestroyComponent();
		Float = nullptr;
	}
	for (UStaticMeshComponent* Piece : Line_)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Line_.Reset();
}

void UAshenKitComponent::WorkTick(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Game)
	{
		return;
	}
	if (Angling > 0)
	{
		Fish(DeltaTime);
		return;
	}
	if (Working_ < 0)
	{
		// Whether there is water to cast into is asked now and then, not every frame.
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - WaterLooked > 0.4 || Now < WaterLooked)
		{
			WaterLooked = Now;
			bWaterSeen = bRichSeen = false;
			if (!IsValid(Inside) && !Raid() && Hero->GetVelocity().Size2D() < 200.f && AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 900.f).IsEmpty())
			{
				const FVector From = Hero->GetActorLocation();
				if (AAshenFishSpot* Rich = AAshenFishSpot::Near(GetWorld(), From, 640.f))
				{
					WaterSeen = Rich->GetActorLocation();
					bWaterSeen = bRichSeen = true;
				}
				else
				{
					bWaterSeen = AshenWaters::Before(GetWorld(), From, FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f).Vector(), WaterSeen);
				}
			}
		}
		return;
	}
	if (Working_ <= 2)
	{
		// The sound and the chips, as the tool lands.
		WorkFor += CourtPlace != INDEX_NONE || Gathering >= 0.f ? DeltaTime * (1.f + 0.03f * (Game->TradeLevel(Working_ == 0 ? TEXT("Mining") : Working_ == 1 ? TEXT("Logging") : TEXT("Herbalism")) - 1)) : 0.f;
		UntilKnock -= DeltaTime;
		if (UntilKnock <= 0.f)
		{
			UntilKnock = Working_ == 2 ? 0.9f : 1.05f;
			const FVector At = Hero->GetActorLocation() + Hero->GetActorForwardVector() * 85.f + FVector(0.f, 0.f, Working_ == 1 ? -10.f : -45.f);
			FAshenLook Look = FAshenLook::Of(Working_ == 0 ? TEXT("Fire") : TEXT("Nature"));
			AAshenSparks::Play(GetWorld(), At, EAshenSpell::HitSpark, Working_ == 2 ? 60.f : 85.f, 0.f, nullptr, &Look);
			AshenVoice::Play(this, Working_ == 0 ? TEXT("pick") : Working_ == 1 ? TEXT("chop") : TEXT("reap"), Working_ == 2 ? 0.5f : 0.7f);
		}
	}
	if (CourtPlace == INDEX_NONE)
	{
		if (Gathering < 0.f)
		{
			Working_ = INDEX_NONE;
			PutToolBy();
		}
		return;
	}
	AAshenCourt* Yard = Court();
	if (!Yard || Hero->GetVelocity().Size2D() > 120.f || SwingStep != INDEX_NONE || bBlocking || !AshenCombat::IsAlive(Hero))
	{
		Working_ = CourtPlace = INDEX_NONE;
		PutToolBy();
		return;
	}
	if (WorkFor >= WorkTakes)
	{
		static const TCHAR* Trades[] = { TEXT("Mining"), TEXT("Logging"), TEXT("Herbalism") };
		FString Got = Yard->Reap(CourtPlace) + Game->Practise(Trades[Working_], 2 + 2 * WorkRank);
		Game->Save();
		Working_ = CourtPlace = INDEX_NONE;
		PutToolBy();
		Tell(Got, 3.5f);
	}
}

bool UAshenKitComponent::CastLine()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	WaterLooked = -1.0;
	WorkTick(0.f);
	if (!Hero || !bWaterSeen || Working_ >= 0)
	{
		return false;
	}
	TakeTool(TEXT("tool_rod"));
	if (!Tool)
	{
		return false;
	}
	bRichWater = bRichSeen;
	FloatAt = WaterSeen + FVector(FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-35.f, 35.f), 0.f);
	FishedFrom = Hero->GetActorLocation();
	Working_ = 3;
	Angling = 1;
	FishFor = CastFor_ = 0.f;
	FishWait = FMath::FRandRange(3.f, 7.5f) * (bRichWater ? 0.8f : 1.f);
	const FVector Toward = FloatAt - FishedFrom;
	Hero->SetActorRotation(FRotator(0.f, Toward.Rotation().Yaw, 0.f));
	Float = NewObject<UStaticMeshComponent>(Hero);
	Float->SetStaticMesh(Crafted(TEXT("tool_float")));
	Float->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Float->SetUsingAbsoluteLocation(true);
	Float->SetUsingAbsoluteRotation(true);
	Float->SetUsingAbsoluteScale(true);
	Float->SetupAttachment(Hero->GetRootComponent());
	Float->RegisterComponent();
	UStaticMesh* Thread = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	for (int32 Index = 0; Index < LineParts; ++Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Hero);
		Part->SetStaticMesh(Thread);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->SetupAttachment(Hero->GetRootComponent());
		Part->RegisterComponent();
		AshenCombat::Tint(Part, FLinearColor(0.75f, 0.74f, 0.7f));
		Line_.Add(Part);
	}
	AshenVoice::Play(this, TEXT("swing_light"), 0.5f);
	return true;
}

void UAshenKitComponent::EndFishing(const FString& Why)
{
	Angling = 0;
	Working_ = INDEX_NONE;
	PutToolBy();
	if (!Why.IsEmpty())
	{
		Tell(Why, 4.f);
	}
}

void UAshenKitComponent::PullLine()
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || (Angling == 1 && FishFor < 0.7f))
	{
		return;
	}
	if (Angling == 1)
	{
		EndFishing(TEXT("Too soon. Nothing on the hook."));
	}
	else if (Angling == 2)
	{
		Hooked = Game->Bite(bRichWater);
		const FAshenFish* Kind = UAshenGame::FishKinds().FindByPredicate([this](const FAshenFish& Each) { return Hooked == Each.Key; });
		FishRank = Kind ? Kind->Rank : 0;
		Angling = 3;
		FishFor = 0.f;
		FishGot = 0.32f;
		FishPos = 0.35f;
		FishPace = 0.f;
		FishSeed = FMath::FRand() * 9.f;
		// Practice widens the light a little.
		FishWide = 0.15f - FishRank * 0.017f + 0.0018f * (Game->TradeLevel(TEXT("Fishing")) - 1);
		LiftLeft = 0.23f;
		AshenVoice::Play(this, TEXT("step_water"), 0.6f);
	}
	else
	{
		LiftLeft = 0.23f;
	}
}

void UAshenKitComponent::Fish(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!AshenCombat::IsAlive(Hero) || !Game || !Tool || FVector::Dist2D(Hero->GetActorLocation(), FishedFrom) > 60.0 || SwingStep != INDEX_NONE || bBlocking || Screen.IsValid())
	{
		EndFishing(FString());
		return;
	}
	const FAshenLook Water = FAshenLook::Of(TEXT("Water"));
	FishFor += DeltaTime;
	CastFor_ += DeltaTime;
	LiftLeft -= DeltaTime;
	const APlayerController* Controller = Cast<APlayerController>(Hero->GetController());
	const bool bHeld = LiftLeft > 0.f || (Controller && (Controller->IsInputKeyDown(AshenUi::KeyFor(TEXT("interact"))) || Controller->IsInputKeyDown(EKeys::F)));
	if (Angling == 1)
	{
		if (CastFor_ >= 1.4f && CastFor_ - DeltaTime < 1.4f)
		{
			AAshenSparks::Play(GetWorld(), FloatAt + FVector(0.f, 0.f, 12.f), EAshenSpell::ShotBurst, 34.f, 0.f, nullptr, &Water);
		}
		if (FishFor > FishWait)
		{
			Angling = 2;
			FishFor = 0.f;
			AshenVoice::Play(this, TEXT("reap"), 0.5f);
			AAshenSparks::Play(GetWorld(), FloatAt + FVector(0.f, 0.f, 12.f), EAshenSpell::ShotBurst, 52.f, 0.f, nullptr, &Water);
		}
	}
	else if (Angling == 2)
	{
		if (FishFor > 1.05f)
		{
			EndFishing(TEXT("It took the bait and left."));
			return;
		}
	}
	else
	{
		// Ashen Descent's own reel: the hook climbs while the line is wound and sinks when it is let go.
		FishPace += (bHeld ? 2.3f : -2.f) * DeltaTime;
		FishPace *= FMath::Pow(0.18f, DeltaTime);
		FishPos += FishPace * DeltaTime;
		if (FishPos < 0.f || FishPos > 1.f)
		{
			FishPos = FMath::Clamp(FishPos, 0.f, 1.f);
			FishPace = 0.f;
		}
		const float Quick = 0.55f + FishRank * 0.30f;
		FishZone = 0.5f + 0.36f * FMath::Sin(FishFor * Quick + FishSeed) * FMath::Cos(FishFor * Quick * 0.43f + FishSeed * 2.f);
		const bool bIn = FMath::Abs(FishPos - FishZone) < FishWide;
		FishGot += (bIn ? 0.26f - FishRank * 0.02f : -0.17f - FishRank * 0.025f) * DeltaTime;
		UntilKnock -= DeltaTime;
		if (UntilKnock <= 0.f)
		{
			UntilKnock = 0.55f;
			AAshenSparks::Play(GetWorld(), FloatAt + FVector(0.f, 0.f, 12.f), EAshenSpell::ShotBurst, 26.f + 12.f * FishRank, 0.f, nullptr, &Water);
		}
		if (FishGot <= 0.f)
		{
			EndFishing(TEXT("The line went slack. It got away."));
			return;
		}
		if (FishGot >= 1.f)
		{
			const FString Said = Game->Land(Hooked);
			AAshenSparks::Play(GetWorld(), FloatAt + FVector(0.f, 0.f, 30.f), EAshenSpell::ShotBurst, 110.f, 0.f, nullptr, &Water);
			AshenVoice::Play(this, FishRank >= 2 ? TEXT("level") : TEXT("coin"), 0.8f);
			EndFishing(Said);
			return;
		}
	}
	// The float, and the line down to it from the end of the rod.
	const FVector Tip = Tool->GetComponentTransform().TransformPosition(FVector(12.f, 0.f, 228.f));
	const double Now = GetWorld()->GetTimeSeconds();
	const double Bob = Angling == 2 ? -14.0 : Angling == 3 ? FMath::Sin(Now * 9.0) * 5.0 - 5.0 : FMath::Sin(Now * 2.0) * 1.8;
	FVector End = FloatAt + FVector(0.0, 0.0, 3.0 + Bob);
	double Sag = Angling == 3 ? 4.0 : 36.0;
	if (Angling == 1 && CastFor_ < 1.4f)
	{
		// It flies out from the tip as the rod comes over.
		const double U = FMath::Clamp((CastFor_ - 0.55) / 0.85, 0.0, 1.0);
		End = U <= 0.0 ? Tip - FVector(0.0, 0.0, 22.0) : FMath::Lerp(Tip, End, U) + FVector(0.0, 0.0, FMath::Sin(U * UE_DOUBLE_PI) * 110.0);
		Sag = 10.0;
	}
	if (Float)
	{
		Float->SetWorldLocation(End);
	}
	FVector Last = Tip;
	for (int32 Index = 0; Index < Line_.Num(); ++Index)
	{
		const double U = (Index + 1.0) / Line_.Num();
		const FVector Next = FMath::Lerp(Tip, End + FVector(0.0, 0.0, 6.0), U) - FVector(0.0, 0.0, FMath::Sin(U * UE_DOUBLE_PI) * Sag);
		const FVector Along = Next - Last;
		Line_[Index]->SetWorldLocationAndRotation((Last + Next) / 2.0, FRotationMatrix::MakeFromZ(Along.GetSafeNormal()).ToQuat());
		Line_[Index]->SetWorldScale3D(FVector(0.006, 0.006, Along.Size() / 100.0));
		Last = Next;
	}
}
