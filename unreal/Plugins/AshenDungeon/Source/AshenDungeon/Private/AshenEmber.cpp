#include "AshenSave.h"
#include "AshenKitComponent.h"
#include "AshenCombat.h"
#include "AshenFloor.h"
#include "AshenFlow.h"
#include "AshenMonster.h"
#include "AshenShop.h"
#include "AshenSparks.h"
#include "AshenTown.h"
#include "AshenStage.h"
#include "AshenVoice.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

// ---- the Last Ember

namespace
{
	constexpr int32 EmberGold = 150000;
}

TArray<UAshenGame::FEmberNeed> UAshenGame::EmberBill()
{
	TArray<FEmberNeed> Bill;
	Bill.Add({ TEXT("fe"), TEXT("Phoenix Feather"), Hero().Potions.FindRef(TEXT("fe")), 1 });
	const TPair<const TCHAR*, int32> Stuffs[] = { { TEXT("core"), 3 }, { TEXT("ess"), 6 }, { TEXT("heartbloom"), 15 }, { TEXT("starlily"), 15 }, { TEXT("starmetal"), 3 } };
	for (const TPair<const TCHAR*, int32>& Each : Stuffs)
	{
		const FAshenMaterial* Is = MaterialOf(Each.Key);
		Bill.Add({ Each.Key, Is ? FString(Is->Name) : FString(Each.Key), Have(Each.Key), Each.Value });
	}
	Bill.Add({ TEXT("gold"), TEXT("Cinders"), Hero().Gold, EmberGold });
	return Bill;
}

FString UAshenGame::LightEmber()
{
	if (Hero().bEmber)
	{
		return TEXT("You already carry The Last Ember. You can only have one.");
	}
	for (const FEmberNeed& Each : EmberBill())
	{
		if (Each.Have < Each.Need)
		{
			return TEXT("You do not have everything the table asks for yet.");
		}
	}
	for (const FEmberNeed& Each : EmberBill())
	{
		if (Each.Key == TEXT("gold"))
		{
			Hero().Gold -= Each.Need;
		}
		else if (Each.Key == TEXT("fe"))
		{
			Hero().Potions.FindOrAdd(TEXT("fe")) -= Each.Need;
		}
		else
		{
			Gain(Each.Key, -Each.Need);
		}
	}
	Hero().bEmber = true;
	Save();
	return TEXT("The Last Ember is lit again.");
}

bool UAshenGame::BurnEmber()
{
	if (!Hero().bEmber)
	{
		return false;
	}
	Hero().bEmber = false;
	// Kept at once, so that closing the game does not bring it back.
	Save();
	return true;
}

void UAshenKitComponent::Rise()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero)
	{
		return;
	}
	Risen = GetWorld()->GetTimeSeconds() + 4.0;
	AshenCombat::SetNumber(Hero, TEXT("Current HP"), AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0));
	AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), AshenCombat::GetNumber(Hero, TEXT("MaxMana")));
	Ails.Reset();
	Dragged = 0.f;
	const FAshenLook Fire = FAshenLook::Of(TEXT("Fire"));
	AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Nova, 520.f, 0.f, nullptr, &Fire);
	AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Heal, 130.f, 1.4f, Hero, &Fire);
	AshenVoice::Play(this, TEXT("level"));
	// The heat throws back whoever stood over the fallen.
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 520.f))
	{
		const FVector Away = (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
		AshenCombat::Shove(Enemy, Away, 620.f);
		UAshenMonsterComponent* Look = Enemy->FindComponentByClass<UAshenMonsterComponent>();
		if (Look && AshenCombat::WeightOf(Enemy) < 1500.f)
		{
			Look->Stun = FMath::Max(Look->Stun, 1.2f);
		}
	}
	ShowCard(TEXT("The Last Ember burns out"), TEXT("and you rise where you fell"));
	Tell(TEXT("Only a Rekindling Table can light another. The first stands in the Apothecary of Mirefen, the town of floor 60."), 9.f);
}

// ---- the school at the Beast Pen

const TArray<UAshenGame::FManual>& UAshenGame::ManualKinds()
{
	static const TArray<FManual> All = {
		{ TEXT("hp"), TEXT("Iron Constitution"), TEXT("+6% health") },
		{ TEXT("dm"), TEXT("Fang and Claw"), TEXT("+5% damage") },
		{ TEXT("ar"), TEXT("Hardened Hide"), TEXT("+2% armour") },
		{ TEXT("xp"), TEXT("Quick Study"), TEXT("+10% companion experience") } };
	return All;
}

int32 UAshenGame::TaughtOf(FName Pet, const TCHAR* Manual)
{
	return Hero().Taught.FindRef(FName(*FString::Printf(TEXT("%s_%s"), *Pet.ToString().ToLower(), Manual)));
}

int32 UAshenGame::LevelOf(FName Pet)
{
	const FAshenCharacter& Who = Hero();
	const int32* Away = Who.PetLevels.Find(Pet);
	return FMath::Max(1, Pet == CompanionKind() || !Away ? Who.PetLevel : *Away);
}

FString UAshenGame::ReadManual(FName Manual)
{
	const FManual* Is = ManualKinds().FindByPredicate([Manual](const FManual& Each) { return Manual == Each.Key; });
	FAshenCharacter& Who = Hero();
	int32* Held = Who.Manuals.Find(Manual);
	const FName Pet = CompanionKind();
	if (!Is || !Held || *Held <= 0)
	{
		return TEXT("You have none of these");
	}
	if (Who.HeroClass != TEXT("Ranger") || Pet.IsNone())
	{
		return TEXT("Only a Ranger with a companion can use a Training Manual");
	}
	int32& Times = Who.Taught.FindOrAdd(FName(*FString::Printf(TEXT("%s_%s"), *Pet.ToString().ToLower(), Is->Key)));
	if (Times >= MostTaught)
	{
		return FString::Printf(TEXT("Your companion has learned all it can from %s"), Is->Name);
	}
	++Times;
	--*Held;
	Save();
	return FString::Printf(TEXT("Your companion studies %s: %s (%d of %d)"), Is->Name, Is->Gives, Times, MostTaught);
}

FString UAshenGame::Train(FName Pet)
{
	FAshenCharacter& Who = Hero();
	if (Who.HeroClass != TEXT("Ranger") || Pet == CompanionKind() || Pet == TEXT("abom"))
	{
		return TEXT("Only a Ranger's second companion can be trained here");
	}
	const FString Called = AshenData::Row<FAshenPetRow>(TEXT("DT_Pets"), Pet).DisplayName;
	if (Who.Training == Pet)
	{
		Who.Training = NAME_None;
		Save();
		return Called + TEXT(" comes home from its training");
	}
	if (!Who.PetLevels.Contains(Pet))
	{
		Who.PetLevels.Add(Pet, FMath::Max(Who.PetLevel, 1));
	}
	Who.Training = Pet;
	Save();
	return TEXT("Maren will train your companion: ") + Called;
}

FString UAshenGame::School(float Worth)
{
	FAshenCharacter& Who = Hero();
	if (Who.HeroClass != TEXT("Ranger") || Who.Training.IsNone() || Who.Training == CompanionKind())
	{
		return FString();
	}
	int32& Level_ = Who.PetLevels.FindOrAdd(Who.Training, 1);
	int32& Learnt = Who.PetLearnt.FindOrAdd(Who.Training, 0);
	FString Said;
	Learnt += FMath::RoundToInt(Worth * 0.5f * (1.f + 0.15f * FMath::Max(0, Who.Level - Level_)) * (1.f + 0.1f * TaughtOf(Who.Training, TEXT("xp"))));
	while (Level_ < Who.Level && Learnt >= ExperienceFor(Level_))
	{
		Learnt -= ExperienceFor(Level_);
		++Level_;
		Said = FString::Printf(TEXT("   In the Beast Pen, your other companion is level %d"), Level_);
	}
	// At its master's level it waits for its master.
	Learnt = FMath::Min(Learnt, ExperienceFor(Level_));
	return Said;
}

FString UAshenGame::FindManual(bool bBoss, bool bElite)
{
	if (Hero().HeroClass != TEXT("Ranger") || FMath::FRand() >= (bBoss ? 0.12f : bElite ? 0.045f : 0.0025f))
	{
		return FString();
	}
	const FManual& Is = ManualKinds()[FMath::RandHelper(ManualKinds().Num())];
	++Hero().Manuals.FindOrAdd(Is.Key);
	return FString::Printf(TEXT("   A Training Manual: %s. Read it at the Beast Pen"), Is.Name);
}

// ---- the first steps

const TArray<UAshenGame::FLesson>& UAshenGame::FirstSteps()
{
	static const TArray<FLesson> All = {
		{ TEXT("Find your feet"), TEXT("Walk about, and look round with the mouse"), TEXT("up") },
		{ TEXT("Strike"), TEXT("Swing your weapon with {key}"), TEXT("attack") },
		{ TEXT("Dodge"), TEXT("{key} while you walk: nothing can hurt you meanwhile"), TEXT("dodge") },
		{ TEXT("Meet the town"), TEXT("Go in at any shop door with {key}"), TEXT("interact") },
		{ TEXT("Your bag"), TEXT("Open it with {key}: wear what is better"), TEXT("bag") },
		{ TEXT("Your first skill"), TEXT("Use it with {key}"), TEXT("s1") },
		{ TEXT("Into the dark"), TEXT("Go through the gate north of the fountain with {key}"), TEXT("interact") },
		{ TEXT("First blood"), TEXT("Slay a monster"), TEXT("attack") },
		{ TEXT("Deeper"), TEXT("Slay enough of them to open the way down, and take it"), TEXT("interact") },
		{ TEXT("Grow"), TEXT("Open your skills with {key} and learn one"), TEXT("skills") } };
	return All;
}

int32 UAshenGame::StepNow()
{
	const FAshenCharacter& Who = Hero();
	if (!HasChosen() || Who.Level >= 6 || Who.DeepestFloor > 4)
	{
		return INDEX_NONE;
	}
	for (int32 Step = 0; Step < FirstSteps().Num(); ++Step)
	{
		if (!(Who.Lessons & (1 << Step)))
		{
			return Step;
		}
	}
	return INDEX_NONE;
}

bool UAshenGame::StepDone(int32 Step)
{
	const int32 Was = StepNow();
	if (Was == INDEX_NONE || !FirstSteps().IsValidIndex(Step) || (Hero().Lessons & (1 << Step)))
	{
		return false;
	}
	Hero().Lessons |= 1 << Step;
	Save();
	return Was == Step;
}

void UAshenKitComponent::Lesson(int32 Step)
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (Game && Game->StepDone(Step) && Game->StepNow() == INDEX_NONE)
	{
		Tell(TEXT("You know the way now. The rest is yours to find."), 6.f);
	}
}

void UAshenKitComponent::GuideTick(float DeltaTime)
{
	UntilLesson -= DeltaTime;
	UAshenGame* Game = UAshenGame::Get(this);
	const AActor* Hero = GetOwner();
	if (UntilLesson > 0.f || !Game || !Hero || !Game->HasChosen() || IsValid(Stage))
	{
		return;
	}
	UntilLesson = 0.4f;
	if (Game->Hero().bEmber && !Game->Hero().bEmberTold && Game->StepNow() != 0)
	{
		Game->Hero().bEmberTold = true;
		Game->Save();
		Tell(TEXT("You carry The Last Ember. It will bring you back from death once."), 8.f);
	}
	if (Game->StepNow() == INDEX_NONE)
	{
		return;
	}
	const FVector Is = Hero->GetActorLocation();
	const double Step = FVector::Dist2D(Is, WalkedFrom);
	WalkedFrom = Is;
	// A leap from place to place is no walk.
	Walked += Step < 600.0 ? Step : 0.0;
	if (Walked > 700.f) Lesson(0);
	if (IsValid(Inside)) Lesson(3);
	if (const AAshenFloor* Below = Floor())
	{
		Lesson(6);
		if (Below->FloorNumber > 1) Lesson(8);
	}
	int32 Slain = 0;
	for (const TPair<FName, int32>& Each : Game->Hero().Slain)
	{
		Slain += Each.Value;
	}
	if (Slain > 0) Lesson(7);
}

FString UAshenGame::TryEmber(const FString& What)
{
#if UE_BUILD_SHIPPING
	return FString();
#else
	FAshenCharacter& Who = Hero();
	if (What == TEXT("dark")) { Who.bEmber = false; }
	if (What == TEXT("ember")) { Who.bEmber = true; }
	if (What == TEXT("bill")) { Who.Gold += 200000; for (const FEmberNeed& Each : EmberBill()) { if (Each.Key == TEXT("fe")) { Who.Potions.Add(TEXT("fe"), 1); } else if (Each.Key != TEXT("gold")) { Who.Materials.FindOrAdd(Each.Key) += Each.Need; } } }
	if (What == TEXT("nofeather")) { Who.Potions.Remove(TEXT("fe")); }
	if (What == TEXT("manuals")) { for (const FManual& Each : ManualKinds()) { Who.Manuals.Add(Each.Key, 2); } }
	if (What == TEXT("school")) { return School(4000.f) + FString::Printf(TEXT(" learnt %d"), Who.PetLearnt.FindRef(Who.Training)); }
	if (What == TEXT("new")) { Who.Level = 1; Who.DeepestFloor = 1; Who.Lessons = 0; }
	return FString::Printf(TEXT("ember %d feathers %d gold %d step %d lessons %d level %d pet %s %d training %s"), Who.bEmber, Who.Potions.FindRef(TEXT("fe")), Who.Gold, StepNow(), Who.Lessons, Who.Level, *CompanionKind().ToString(), Who.PetLevel, *Who.Training.ToString());
#endif
}
