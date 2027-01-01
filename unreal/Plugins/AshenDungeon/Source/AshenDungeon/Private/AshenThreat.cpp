#include "AshenThreat.h"

#include "AIController.h"
#include "AshenCombat.h"
#include "AshenData.h"
#include "AshenFloor.h"
#include "AshenKitComponent.h"
#include "AshenMonster.h"
#include "AshenPet.h"
#include "AshenSave.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "BrainComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

TWeakObjectPtr<AActor>& AshenThreat::Doing()
{
	static TWeakObjectPtr<AActor> Now;
	return Now;
}

float AshenThreat::Provokes(const AActor* Who)
{
	if (const AAshenPet* Pet = Cast<AAshenPet>(Who))
	{
		return Pet->Provokes();
	}
	const UAshenGame* Game = Who && Who->FindComponentByClass<UAshenKitComponent>() ? UAshenGame::Get(Who) : nullptr;
	if (!Game)
	{
		return 1.f;
	}
	const FString Role = AshenData::Row<FAshenPathRow>(TEXT("DT_Paths"), const_cast<UAshenGame*>(Game)->Hero().Path).Role;
	return Role == TEXT("T") ? 3.f : 1.f;
}

int32 AshenThreat::Company(const UObject* World)
{
	const UWorld* Here = World ? World->GetWorld() : nullptr;
	const AGameStateBase* State = Here ? Here->GetGameState() : nullptr;
	return FMath::Clamp(State ? State->PlayerArray.Num() : 1, 1, 8);
}

float AshenThreat::CompanyHealth(const UObject* World) { return 1.f + 0.85f * (Company(World) - 1); }
float AshenThreat::CompanyHarm(const UObject* World) { return 1.f + 0.12f * (Company(World) - 1); }

void UAshenMonsterComponent::Anger(AActor* Who, float Much)
{
	if (Who && Much > 0.f)
	{
		Threat.FindOrAdd(Who) += Much;
	}
}

void UAshenMonsterComponent::Taunt(AActor* Who, float Seconds)
{
	if (!Who)
	{
		return;
	}
	float Most = 1.f;
	for (const TPair<TWeakObjectPtr<AActor>, float>& Each : Threat)
	{
		Most = FMath::Max(Most, Each.Value);
	}
	// Past everybody else by a good way, so that it stays when the rage has gone.
	float& Mine = Threat.FindOrAdd(Who);
	Mine = FMath::Max(Mine, Most * 1.3f);
	Taunter = Who;
	TauntLeft = FMath::Max(TauntLeft, Seconds);
	After = Who;
	Weak = FMath::Max(Weak, Seconds);
}

AActor* UAshenMonsterComponent::Mark() const
{
	return After.IsValid() ? After.Get() : UGameplayStatics::GetPlayerPawn(this, 0);
}

float UAshenMonsterComponent::ThreatShare(const AActor* Who) const
{
	float Own = 0.f, Other = 0.f;
	for (const TPair<TWeakObjectPtr<AActor>, float>& Each : Threat)
	{
		(Each.Key.Get() == Who ? Own : Other) = FMath::Max(Each.Key.Get() == Who ? Own : Other, Each.Value);
	}
	return Own <= 0.f && Other <= 0.f ? 1.f : Own / FMath::Max(Other, 0.001f);
}

bool UAshenMonsterComponent::MindThreat(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	TauntLeft = FMath::Max(0.f, TauntLeft - DeltaTime);
	// Out of the fight, or out of the world, they are forgotten.
	for (auto It = Threat.CreateIterator(); It; ++It)
	{
		const AActor* Who = It->Key.Get();
		const AAshenPet* Pet = Cast<AAshenPet>(Who);
		if (!Who || (Pet && Pet->IsDown()))
		{
			It.RemoveCurrent();
			continue;
		}
		// Old wrongs fade a little.
		It->Value *= FMath::Exp(-0.02f * DeltaTime);
	}
	if (!(TauntLeft > 0.f && Taunter.IsValid() && Threat.Contains(Taunter)))
	{
		// It changes its mind only for somebody clearly worse than the one it is after.
		AActor* Worst = Threat.Contains(After) ? After.Get() : Player;
		float Most = Threat.FindRef(Worst) * 1.15f;
		for (const TPair<TWeakObjectPtr<AActor>, float>& Each : Threat)
		{
			if (Each.Value > Most && Each.Key.Get() != Worst)
			{
				Most = Each.Value;
				Worst = Each.Key.Get();
			}
		}
		After = Worst;
	}
	AAshenPet* Pet = Cast<AAshenPet>(After.Get());
	// The great ones keep to the hero: their fights are built about them.
	if (!Pet || !Monster || Race == TEXT("raid") || Race == TEXT("anchor") || Role.IsNone() || FeatLeft > 0.f || FeatRush > 0.f || Monster->GetDistanceTo(Pet) > 1800.f)
	{
		BiteLeft = -1.f;
		return false;
	}
	AAIController* AI = Cast<AAIController>(Monster->GetController());
	if (!AI)
	{
		return false;
	}
	if (UBrainComponent* Mind = AI->FindComponentByClass<UBrainComponent>(); Mind && Mind->IsRunning())
	{
		Mind->StopLogic(TEXT("Fighting"));
	}
	UntilBite -= DeltaTime;
	if (Stun > 0.f || Fear > 0.f)
	{
		BiteLeft = -1.f;
		AI->StopMovement();
		if (Fear > 0.f && Stun <= 0.f)
		{
			Monster->AddMovementInput((Monster->GetActorLocation() - Pet->GetActorLocation()).GetSafeNormal2D());
		}
		return true;
	}
	const bool bShoots = Role == TEXT("archer") || Role == TEXT("mage");
	const FVector Toward = (Pet->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D();
	const float Far = AshenCombat::Gap(Monster, Pet->GetActorLocation());
	Monster->GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed * (Slow > 0.f ? 0.5f : 1.f);
	if (BiteLeft >= 0.f)
	{
		BiteLeft -= DeltaTime;
		if (BiteLeft < 0.f && Far < (bShoots ? 1100.f : 190.f))
		{
			if (bShoots)
			{
				const FAshenLook Look = FAshenLook::Of(Magic());
				AAshenSparks::Line(GetWorld(), Monster->GetActorLocation() + FVector(0.f, 0.f, 25.f), Pet->GetActorLocation(), Look);
			}
			Pet->Wound(Role == TEXT("brute") || bLeads ? 1.7f : 1.f, Weak > 0.f);
		}
		return true;
	}
	if (Far > (bShoots ? 800.f : 105.f))
	{
		UntilPath -= DeltaTime;
		if (Root <= 0.f && (AI->GetMoveStatus() == EPathFollowingStatus::Type::Idle || UntilPath <= 0.f))
		{
			UntilPath = 0.6f;
			AI->MoveToActor(Pet, bShoots ? 600.f : 70.f);
		}
		return true;
	}
	AI->StopMovement();
	Monster->SetActorRotation(FMath::RInterpConstantTo(Monster->GetActorRotation(), FRotator(0.f, Toward.Rotation().Yaw, 0.f), DeltaTime, 420.f));
	if (UntilBite <= 0.f)
	{
		UntilBite = bShoots ? 2.6f : 1.7f;
		BiteLeft = 0.42f;
		Strike();
	}
	return true;
}
