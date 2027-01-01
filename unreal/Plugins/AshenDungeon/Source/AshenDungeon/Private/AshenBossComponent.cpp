#include "AshenBossComponent.h"

#include "AshenCombat.h"
#include "AshenKitComponent.h"
#include "AshenMonster.h"
#include "AshenOmen.h"
#include "AshenSigil.h"
#include "AshenVoice.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	struct FBossCast { const TCHAR* Skill; const TCHAR* Name; const TCHAR* Tip; float Takes; bool bAnswer; };
	const FBossCast& BossCast(FName Skill)
	{
		static const FBossCast All[] = {
			{ TEXT("volley"), TEXT("Volley"), TEXT("Slip between the shots"), 0.9f, false }, { TEXT("hurl"), TEXT("Great Throw"), TEXT("Step aside"), 0.9f, false }, { TEXT("cleave"), TEXT("Cleave"), TEXT("Get out of its way"), 0.8f, false },
			{ TEXT("ring"), TEXT("Ring of Blades"), TEXT("Stand in a gap"), 1.2f, false }, { TEXT("dash"), TEXT("Rush"), TEXT("Sidestep"), 0.8f, false }, { TEXT("blink"), TEXT("Blink"), TEXT("Watch your back"), 0.6f, false },
			{ TEXT("pull"), TEXT("Drag"), TEXT("Brace, then run"), 1.f, false }, { TEXT("howl"), TEXT("Howl"), TEXT("It quickens"), 0.8f, false }, { TEXT("summon"), TEXT("Call for Aid"), TEXT("Stun it to stop the call!"), 1.8f, true },
			{ TEXT("split"), TEXT("Split"), TEXT("Stun it to stop it splitting!"), 1.8f, true }, { TEXT("heal"), TEXT("Mend"), TEXT("Stun it to stop the healing!"), 2.4f, true }, { TEXT("ward"), TEXT("Ward"), TEXT("Stun it to stop the healing!"), 2.4f, true } };
		static const FBossCast Other = { TEXT(""), TEXT("Falling Blow"), TEXT("Leave the circle"), 0.f, false };
		for (const FBossCast& Each : All)
		{
			if (Skill == Each.Skill)
			{
				return Each;
			}
		}
		return Other;
	}
}

UAshenBossComponent::UAshenBossComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UAshenBossComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Boss = Cast<ACharacter>(GetOwner());
	if (!AshenCombat::IsAlive(Boss))
	{
		ClearWarning();
		return;
	}

	const double MaxHealth = AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0);
	const double Fraction = AshenCombat::GetNumber(Boss, TEXT("Current HP"), MaxHealth) / FMath::Max(MaxHealth, 1.0);
	const int32 NewPhase = Fraction > 0.66 ? 1 : Fraction > 0.33 ? 2 : 3;
	if (NewPhase > Phase)
	{
		Phase = NewPhase;
		Boss->GetCharacterMovement()->MaxWalkSpeed *= 1.15f;
		OnPhaseChanged.Broadcast(Phase);
	}

	// A stun breaks whatever it was about to do.
	UAshenMonsterComponent* Look = Boss->FindComponentByClass<UAshenMonsterComponent>();
	bMet |= Fraction < 1.0 || Boss->GetDistanceTo(UGameplayStatics::GetPlayerPawn(this, 0)) < 1200.f;
	if (Look && Look->Stun > 0.f && (WindUpLeft > 0.f || !Casting.IsNone()))
	{
		ClearWarning();
		Casting = NAME_None;
		SkillCooldown = FMath::Max(SkillCooldown, 4.f);
		SlamCooldown = FMath::Max(SlamCooldown, 2.f);
		AshenVoice::Play(this, TEXT("fall"), 0.7f);
		const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
		if (const UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
		{
			Kit->Tell(TEXT("Interrupted!"), 1.8f);
		}
	}
	if (Look)
	{
		Look->bHeld = !Casting.IsNone();
		if (bMet && !Look->bNameless)
		{
			// From here on the great bar at the top of the screen says it all.
			Look->bNameless = true;
			TInlineComponentArray<USceneComponent*> Pieces(Boss);
			for (USceneComponent* Piece : Pieces)
			{
				if (Piece->GetClass()->GetName() == TEXT("WidgetComponent"))
				{
					Piece->SetHiddenInGame(true);
				}
			}
		}
	}
	if (!Casting.IsNone())
	{
		CastFor += DeltaTime;
		if (CastFor >= CastTime)
		{
			const FName Done = Casting;
			Casting = NAME_None;
			if (AshenCombat::IsAlive(UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				UseSkill(Done);
			}
		}
		return;
	}

	if (WindUpLeft > 0.f)
	{
		WindUpLeft -= DeltaTime;
		if (WindUpLeft <= 0.f)
		{
			LandSlam();
		}
		return;
	}

	SlamCooldown -= DeltaTime;
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	SkillCooldown -= DeltaTime;
	if (SkillCooldown <= 0.f && !Skills.IsEmpty() && AshenCombat::IsAlive(Player) && Boss->GetDistanceTo(Player) < 1200.f)
	{
		const FName Skill = Skills[NextSkill++ % Skills.Num()];
		SkillCooldown = 8.f - Phase;
		if (const FBossCast& Cast = BossCast(Skill); Cast.Takes > 0.f)
		{
			Casting = Skill;
			CastFor = 0.f;
			CastTime = Cast.Takes;
			const FString Kind = Skill == TEXT("summon") || Skill == TEXT("split") ? TEXT("summon") : Skill == TEXT("heal") ? TEXT("heal") : Skill == TEXT("ward") ? TEXT("ward") : Skill == TEXT("howl") ? TEXT("buff") : Skill == TEXT("ring") || Skill == TEXT("pull") ? TEXT("nova") : Skill == TEXT("volley") || Skill == TEXT("hurl") ? TEXT("proj") : TEXT("arc");
			AAshenSigil::Cast(Boss, Kind, Own(), Skill.ToString(), 1, CastTime + 0.25f, (Player->GetActorLocation() - Boss->GetActorLocation()).Rotation());
			if (Skill == TEXT("cleave"))
			{
				AAshenOmen::Raise(GetWorld(), AAshenOmen::Cone(Boss->GetActorLocation() - FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight()), (Player->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D(), 480.f, 55.f), CastTime, FLinearColor(1.f, 0.12f, 0.03f));
			}
			Boss->SetActorRotation(FRotator(0.f, (Player->GetActorLocation() - Boss->GetActorLocation()).Rotation().Yaw, 0.f));
			return;
		}
		UseSkill(Skill);
	}
	if (SlamCooldown <= 0.f && AshenCombat::IsAlive(Player) && Boss->GetDistanceTo(Player) < 1200.f)
	{
		StartSlam(Player->GetActorLocation() - FVector(0.f, 0.f, Player->GetSimpleCollisionHalfHeight()));
		SlamCooldown = SlamInterval[Phase - 1];
	}
}

FAshenBossView UAshenBossComponent::View() const
{
	FAshenBossView Out;
	const UAshenMonsterComponent* Look = GetOwner()->FindComponentByClass<UAshenMonsterComponent>();
	if (!bMet || !Look || !AshenCombat::IsAlive(GetOwner()))
	{
		return Out;
	}
	Out.bOn = true;
	Out.bReels = false;
	Out.Name = Look->DisplayName;
	Out.Colour = FLinearColor(FColor(255, 196, 110));
	Out.Health = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), 1.0), 1.0);
	Out.Phase = Phase;
	Out.Phases = 3;
	Out.bDown = Look->Stun > 0.f;
	if (!Casting.IsNone() || WindUpLeft > 0.f)
	{
		const FBossCast& Cast = BossCast(Casting);
		Out.Cast = Cast.Name;
		Out.Tip = Cast.Tip;
		Out.bAnswer = Cast.bAnswer;
		Out.CastShare = FMath::Clamp(Casting.IsNone() ? 1.f - WindUpLeft / FMath::Max(WindUpTotal, .01f) : CastFor / FMath::Max(CastTime, .01f), 0.f, 1.f);
	}
	return Out;
}

FName UAshenBossComponent::Own() const
{
	const UAshenMonsterComponent* Look = GetOwner()->FindComponentByClass<UAshenMonsterComponent>();
	static const TMap<FName, FName> Kinds = { { TEXT("goblin"), TEXT("Fire") }, { TEXT("skeleton"), TEXT("Death") }, { TEXT("orc"), TEXT("Primal") }, { TEXT("wolf"), TEXT("Ice") }, { TEXT("spider"), TEXT("Nature") }, { TEXT("golem"), TEXT("Earth") }, { TEXT("cultist"), TEXT("Shadow") }, { TEXT("wraith"), TEXT("Death") },
		{ TEXT("imp"), TEXT("Fire") }, { TEXT("minotaur"), TEXT("Primal") }, { TEXT("dragon"), TEXT("Fire") }, { TEXT("bear"), TEXT("Primal") }, { TEXT("crab"), TEXT("Water") }, { TEXT("croc"), TEXT("Water") }, { TEXT("bat"), TEXT("Wind") }, { TEXT("slime"), TEXT("Nature") }, { TEXT("gobtaur"), TEXT("Earth") } };
	const FName* Found = Look ? Kinds.Find(Look->Race) : nullptr;
	return Found ? *Found : FName(TEXT("Shadow"));
}

void UAshenBossComponent::UseSkill(FName Skill)
{
	ACharacter* Boss = Cast<ACharacter>(GetOwner());
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector From = Boss->GetActorLocation();
	const FRotator Aim = (Player->GetActorLocation() - From).Rotation();

	if (Skill == TEXT("volley"))
	{
		for (int32 Shot = -2; Shot <= 2; ++Shot)
		{
			AAshenBolt::FireAtPlayer(Boss, From, Aim + FRotator(0.f, Shot * 14.f, 0.f), 1.f, 750.f, false, Own());
		}
	}
	else if (Skill == TEXT("hurl"))
	{
		AAshenBolt::FireAtPlayer(Boss, From, Aim, 2.f, 1300.f, false, Own());
	}
	else if (Skill == TEXT("dash"))
	{
		Boss->LaunchCharacter(Aim.Vector().GetSafeNormal2D() * 1500.f + FVector(0.f, 0.f, 200.f), true, true);
	}
	else if (Skill == TEXT("blink"))
	{
		Boss->TeleportTo(Player->GetActorLocation() - Player->GetActorForwardVector() * 250.f + FVector(0.f, 0.f, 60.f), Aim);
	}
	else if (Skill == TEXT("summon") || Skill == TEXT("split"))
	{
		if (Summon)
		{
			Summon(2);
		}
	}
	else if (Skill == TEXT("heal") || Skill == TEXT("ward"))
	{
		const double Most = AshenCombat::GetNumber(Boss, TEXT("Max HP"));
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Min(AshenCombat::GetNumber(Boss, TEXT("Current HP")) + Most * 0.08, Most));
		AAshenSparks::Play(GetWorld(), From - FVector(0.f, 0.f, 100.f), EAshenSpell::Heal, 120.f, 1.2f, Boss);
	}
	else if (Skill == TEXT("ring"))
	{
		// Bolts all round, with the gaps in a different place each time.
		const float Turn = FMath::FRandRange(0.f, 22.5f);
		for (int32 Shot = 0; Shot < 16; ++Shot)
		{
			AAshenBolt::FireAtPlayer(Boss, From, FRotator(0.f, Turn + Shot * 22.5f, 0.f), 1.f, 520.f, false, Own());
		}
	}
	else if (Skill == TEXT("cleave"))
	{
		// One great sweep of whatever it holds, over the ground that was marked.
		FAshenLook Look = FAshenLook::Of(Own());
		Look.Way = FRotator(0.f, Boss->GetActorRotation().Yaw, 0.f);
		Look.Blow = 1;
		AAshenSparks::Play(GetWorld(), From + Look.Way.Vector() * 60.f, EAshenSpell::Slash, 320.f, 0.f, nullptr, &Look);
		if (UAshenMonsterComponent* Body = Boss->FindComponentByClass<UAshenMonsterComponent>())
		{
			Body->Strike();
		}
		const FVector Off = Player->GetActorLocation() - From;
		if (Off.Size2D() < 500.f && FVector::DotProduct(Off.GetSafeNormal2D(), Look.Way.Vector()) > 0.5f)
		{
			AshenCombat::Hurt(Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)), 2.f, Boss);
		}
	}
	else if (Skill == TEXT("pull"))
	{
		if (ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			Hero->LaunchCharacter((From - Hero->GetActorLocation()).GetSafeNormal2D() * 1300.f + FVector(0.f, 0.f, 60.f), true, true);
			AAshenSparks::Play(GetWorld(), From, EAshenSpell::Nova, 600.f);
		}
	}
	else if (Skill == TEXT("doom") && WindUpLeft <= 0.f)
	{
		// The great one: nearly the whole hall, and time enough to run.
		const float Radius = SlamRadius, Damage = SlamDamage, Wait = SlamWindUp;
		SlamRadius = 820.f;
		SlamDamage = Damage * 1.8f;
		SlamWindUp = 2.8f;
		StartSlam(From - FVector(0.f, 0.f, Boss->GetSimpleCollisionHalfHeight()));
		SlamRadius = Radius;
		SlamDamage = Damage;
		SlamWindUp = Wait;
		LandRadius = 820.f;
		LandDamage = Damage * 1.8f;
	}
	else if (Skill == TEXT("howl"))
	{
		Boss->GetCharacterMovement()->MaxWalkSpeed *= 1.1f;
		AAshenSparks::Play(GetWorld(), From, EAshenSpell::Slash, 350.f);
	}
	else
	{
		// Curses and webs: a marked circle where the player stands, like a slam.
		StartSlam(Player->GetActorLocation() - FVector(0.f, 0.f, Player->GetSimpleCollisionHalfHeight()));
	}
}

void UAshenBossComponent::StartSlam(const FVector& Target)
{
	SlamLocation = Target;
	LandRadius = SlamRadius;
	LandDamage = SlamDamage;
	WindUpLeft = SlamWindUp;
	WindUpTotal = SlamWindUp;

	Omen = AAshenOmen::Raise(GetWorld(), { { SlamLocation, SlamRadius } }, SlamWindUp, FLinearColor(1.f, 0.12f, 0.03f));
}

void UAshenBossComponent::LandSlam()
{
	ClearWarning();
	const FAshenLook Look = FAshenLook::Of(Own());
	AAshenSparks::Play(GetWorld(), SlamLocation + FVector(0.f, 0.f, 70.f), EAshenSpell::Strike, FMath::Min(LandRadius, 420.f), 0.f, nullptr, &Look);
	AshenVoice::PlayAt(this, TEXT("boom"), SlamLocation, 0.7f);
	if (UAshenMonsterComponent* Body = GetOwner()->FindComponentByClass<UAshenMonsterComponent>())
	{
		Body->Strike();
	}

	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Player && FVector::Dist2D(Player->GetActorLocation(), SlamLocation) <= LandRadius)
	{
		AshenCombat::Hurt(Player, LandDamage, GetOwner());
	}
}

void UAshenBossComponent::ClearWarning()
{
	if (IsValid(Omen))
	{
		Omen->Destroy();
	}
	Omen = nullptr;
	WindUpLeft = 0.f;
}

void UAshenBossComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearWarning();
	Super::EndPlay(EndPlayReason);
}
