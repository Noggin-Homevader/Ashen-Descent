#include "AshenRanks.h"
#include "AshenThreat.h"
#include "AshenStyle.h"
#include "AshenKin.h"

#include "AshenAura.h"
#include "AshenBossComponent.h"
#include "AshenCombat.h"
#include "AshenKitComponent.h"
#include "AshenMonster.h"
#include "AshenSave.h"
#include "AshenSparks.h"
#include "AshenUiOptions.h"
#include "AshenVoice.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

// Ashen Descent's threat ranks. Monsters come from the floor and not from the hero: each floor has a level, three to a floor, and a
// home rank by its depth, and each monster rolls its own rank about that. Health doubles with every rank and harm grows by a third.

namespace
{
	const TCHAR* Letters[] = { TEXT("F"), TEXT("E"), TEXT("D"), TEXT("C"), TEXT("B"), TEXT("A"), TEXT("S"), TEXT("SS"), TEXT("SSS") };
	const TCHAR* Hues[] = { TEXT("9AA0A8"), TEXT("7AC87A"), TEXT("4FC3B0"), TEXT("5A9CFF"), TEXT("B07AFF"), TEXT("FF9A3A"), TEXT("FF4A4A"), TEXT("FF4AB8"), TEXT("FFF08A") };
	// By how far above or below the floor's own rank it stands, from three below to four above.
	constexpr float HealthBy[] = { .125f, .25f, .5f, 1.f, 2.f, 4.f, 8.f, 16.f };
	constexpr float HarmBy[] = { .45f, .55f, .75f, 1.f, 1.35f, 1.8f, 2.45f, 3.3f };
	constexpr int32 LevelBy[] = { -3, -2, -1, 0, 2, 4, 6, 8 };
	constexpr float WorthBy[] = { .25f, .4f, .65f, 1.f, 1.8f, 3.2f, 6.f, 12.f };
	constexpr float OddsOf[] = { 6.f, 12.f, 22.f, 40.f, 14.f, 4.5f, 1.2f, .25f };
	/** What a blow from a monster of the floor's own rank takes of a hero who belongs there, and what a floor's master has over it. */
	constexpr float HomeHarm = .05f, MasterHealth = 2.5f, MasterHarm = 2.f;

	struct FTrait { const TCHAR* Name; float Odds; const TCHAR* Likes; };
	const FTrait Traits_[] = { { TEXT("Armoured"), 3.f, TEXT("golem crab skeleton orc bear minotaur") }, { TEXT("Warded"), 3.f, TEXT("wraith cultist imp") }, { TEXT("Swift"), 3.f, TEXT("wolf bat goblin gobtaur") },
		{ TEXT("Vampiric"), 2.f, TEXT("bat wraith spider") }, { TEXT("Volatile"), 1.4f, TEXT("slime imp goblin") }, { TEXT("Shielding"), 1.6f, TEXT("cultist skeleton") }, { TEXT("Frenzied"), 2.4f, TEXT("wolf orc bear minotaur gobtaur") } };

	int32 At(int32 Above) { return FMath::Clamp(Above, -3, 4) + 3; }
	float Vary(int32 Rank)
	{
		const float Wide = Rank >= 6 ? .03f : Rank >= 4 ? .05f : .07f;
		return 1.f + FMath::Clamp((FMath::FRand() + FMath::FRand() + FMath::FRand() - 1.5f) * 2.f, -2.f, 2.f) * Wide;
	}
}

int32 AshenRanks::LevelOf(int32 Floor) { return FMath::Max(1, 3 * FMath::Max(1, Floor) - 1); }
int32 AshenRanks::HomeOf(int32 Floor) { return Floor >= 95 ? 7 : Floor >= 75 ? 6 : Floor >= 55 ? 5 : Floor >= 40 ? 4 : Floor >= 25 ? 3 : Floor >= 15 ? 2 : Floor >= 5 ? 1 : 0; }
const TCHAR* AshenRanks::Letter(int32 Rank) { return Letters[FMath::Clamp(Rank, 0, 8)]; }
FLinearColor AshenRanks::Hue(int32 Rank) { return FLinearColor(FColor::FromHex(Hues[FMath::Clamp(Rank, 0, 8)])); }
float AshenRanks::Worth(int32 Above) { return WorthBy[At(Above)]; }

FLinearColor AshenRanks::LevelHue(int32 Level, int32 Hero)
{
	const int32 Gap = Level - Hero;
	return FLinearColor(FColor::FromHex(Gap >= 5 ? TEXT("FF4A3A") : Gap >= 3 ? TEXT("FF9A3A") : Gap >= -2 ? TEXT("F4E6C4") : Gap >= -5 ? TEXT("7AD07A") : TEXT("9A9A9A")));
}

float AshenRanks::HomeBlows()
{
	const int32 Grit = AshenUi::Choices().Grit;
	return Grit <= 0 ? 9.f : Grit == 1 ? 14.f : 26.f;
}

void UAshenMonsterComponent::Rank(int32 Floor, int32 Kind)
{
	const int32 Home = AshenRanks::HomeOf(Floor);
	int32 Up = Kind == 2 ? 3 : 2;
	if (Kind == 0)
	{
		float Sum = 0.f;
		for (const float Each : OddsOf) { Sum += Each; }
		float Throw = FMath::FRand() * Sum;
		int32 Which = 0;
		while (Which < 7 && Throw >= OddsOf[Which]) { Throw -= OddsOf[Which++]; }
		Up = Which - 3;
		Up = Role == TEXT("brute") ? FMath::Max(Up, 0) : Up;
		Up = bLeads ? FMath::Max(Up, 1) : Up;
	}
	RankNo = FMath::Clamp(Home + Up, 0, 7);
	Above = FMath::Clamp(Up > 0 ? Up : RankNo - Home, -3, 4);
	FloorLevel = AshenRanks::LevelOf(Floor);
	Level = FMath::Max(1, FloorLevel + LevelBy[At(Above)] + (Kind == 0 ? FMath::RandRange(-1, 1) : 0));
	Mastery = Kind;
	bUnsized = true;
	// From D up it has something of its own about it, and from B a second thing.
	const int32 Many = Kind != 0 ? 0 : RankNo >= 4 ? 2 : RankNo >= 2 ? 1 : 0;
	for (int32 Count = 0; Count < Many; ++Count)
	{
		float Sum = 0.f, Odds[UE_ARRAY_COUNT(Traits_)];
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Traits_); ++Index)
		{
			Odds[Index] = Traits.Contains(Traits_[Index].Name) ? 0.f : Traits_[Index].Odds * (FString(Traits_[Index].Likes).Contains(Race.ToString()) ? 2.6f : 1.f);
			Sum += Odds[Index];
		}
		float Throw = FMath::FRand() * Sum;
		int32 Which = 0;
		while (Which < UE_ARRAY_COUNT(Traits_) - 1 && Throw >= Odds[Which]) { Throw -= Odds[Which++]; }
		Traits.Add(Traits_[Which].Name);
	}
	if (Has(TEXT("Swift")))
	{
		ChaseSpeed *= 1.25f;
	}
	if (Kind == 0 && RankNo >= 6 && Up >= 1)
	{
		// What stands so far above its floor has a name.
		static const TCHAR* First[] = { TEXT("Vor"), TEXT("Ghal"), TEXT("Mor"), TEXT("Skar"), TEXT("Dra"), TEXT("Uth"), TEXT("Zar"), TEXT("Kel"), TEXT("Hroth"), TEXT("Bal"), TEXT("Nyx"), TEXT("Thul"), TEXT("Gor"), TEXT("Az"), TEXT("Xar") };
		static const TCHAR* Second[] = { TEXT("gath"), TEXT("mok"), TEXT("rak"), TEXT("vane"), TEXT("thar"), TEXT("goth"), TEXT("zul"), TEXT("dren"), TEXT("kash"), TEXT("mir"), TEXT("bane"), TEXT("rok"), TEXT("esh"), TEXT("dun") };
		static const TCHAR* Third[] = { TEXT("the Unburied"), TEXT("Ash-Eater"), TEXT("the Hollow Crown"), TEXT("Marrowlord"), TEXT("the Last Howl"), TEXT("Gravebreaker"), TEXT("the Red Tithe"), TEXT("Night's Hunger"), TEXT("the Unforgiven"), TEXT("Worldscar"), TEXT("of the Ninth Seal"), TEXT("the Oathless") };
		DisplayName = FString(First[FMath::RandHelper(UE_ARRAY_COUNT(First))]) + Second[FMath::RandHelper(UE_ARRAY_COUNT(Second))] + TEXT(" ") + Third[FMath::RandHelper(UE_ARRAY_COUNT(Third))];
	}
	DisplayName = FString::Printf(TEXT("Lv %d  [%s] %s%s"), Level, AshenRanks::Letter(RankNo), Traits.Num() ? *(AshenStyle::Said(Traits[0]) + TEXT(" ")) : TEXT(""), *DisplayName);
}

void UAshenMonsterComponent::MindRank(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const UAshenKitComponent* Kit = Player ? Player->FindComponentByClass<UAshenKitComponent>() : nullptr;
	if (!Monster || Level <= 0)
	{
		return;
	}
	if (bUnsized && Kit && Kit->IsReady())
	{
		// Sized for a hero of the floor's own level, but never for more than the one who came has, down to a third of it.
		bUnsized = false;
		const FAshenRaceRow Kind = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Race);
		const float Life = FMath::Clamp(Kind.HealthMod > 0.f ? Kind.HealthMod : 1.f, .6f, 2.2f) * (Mastery ? MasterHealth : Role == TEXT("archer") || Role == TEXT("mage") ? .85f : Role == TEXT("cleric") ? .9f : 1.f);
		const float Harm = FMath::Clamp(Kind.DamageMod > 0.f ? Kind.DamageMod : 1.f, .7f, 1.5f) * (Mastery == 2 ? 1.2f : Mastery == 1 ? MasterHarm : Role == TEXT("brute") ? 1.1f : Role == TEXT("archer") ? .85f : Role == TEXT("mage") ? 1.05f : Role == TEXT("cleric") ? .7f : 1.f);
		const float Full = FMath::Max(1.f, FMath::RoundToFloat(AshenRanks::HomeBlows() * Kit->FloorBlow(FloorLevel) * HealthBy[At(Mastery ? 2 : Above)] * Life * (bHunt ? 2.5f : 1.f) * (Kin ? Kin->Health : 1.f) * Vary(RankNo) * (Mastery == 2 ? 1.4f : 1.f) * AshenThreat::CompanyHealth(this)));
		const double Left = AshenCombat::GetNumber(Monster, TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(Monster, TEXT("Max HP"), 1.0), 1.0);
		AshenCombat::SetNumber(Monster, TEXT("Max HP"), Full);
		AshenCombat::SetNumber(Monster, TEXT("Current HP"), FMath::Max(Full * Left, 1.0));
		DamageScale = HomeHarm * Kit->FloorHealth(FloorLevel) * HarmBy[At(Mastery ? 2 : Above)] * Harm * (Kin ? Kin->Harm : 1.f) * Vary(RankNo) * (FloorLevel < 4 ? .8f : 1.f) * AshenThreat::CompanyHarm(this);
	}
	const bool bLives = AshenCombat::IsAlive(Monster);
	Guarded = FMath::Max(0.f, Guarded - DeltaTime);
	if (bLives && Has(TEXT("Shielding")) && Player && FVector::Dist(Player->GetActorLocation(), Monster->GetActorLocation()) < 1200.0)
	{
		UntilGuard -= DeltaTime;
		if (UntilGuard <= 0.f)
		{
			UntilGuard = 9.f;
			const FAshenLook Look = FAshenLook::Of(TEXT("Holy"));
			for (TActorIterator<ACharacter> Each(GetWorld()); Each; ++Each)
			{
				UAshenMonsterComponent* Friend = *Each != Monster && AshenCombat::IsAlive(*Each) ? Each->FindComponentByClass<UAshenMonsterComponent>() : nullptr;
				if (Friend && FVector::Dist(Each->GetActorLocation(), Monster->GetActorLocation()) < 700.0)
				{
					Friend->Guarded = 4.f;
					AAshenSparks::Play(GetWorld(), Each->GetActorLocation(), EAshenSpell::Rise, 70.f, 1.f, *Each, &Look);
				}
			}
		}
	}
	if (!bLives && !bBurst && Has(TEXT("Volatile")))
	{
		// It swells for a moment first: time to step back.
		bBurst = true;
		const FAshenLook Look = FAshenLook::Of(TEXT("Fire"));
		const FVector Where = Monster->GetActorLocation();
		AAshenSparks::Play(GetWorld(), Where - FVector(0.0, 0.0, 70.0), EAshenSpell::Field, 230.f, .8f, nullptr, &Look);
		FTimerHandle Fuse;
		GetWorld()->GetTimerManager().SetTimer(Fuse, FTimerDelegate::CreateWeakLambda(this, [this, Where, Look]
		{
			AAshenSparks::Play(GetWorld(), Where, EAshenSpell::Nova, 230.f, 0.f, nullptr, &Look);
			AshenVoice::PlayAt(this, TEXT("land_Fire"), Where, .7f);
			ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
			if (Hero && AshenCombat::IsAlive(Hero) && FVector::Dist2D(Hero->GetActorLocation(), Where) < 240.0)
			{
				AshenCombat::Hurt(Hero, 2.f, GetOwner());
			}
		}), .8f, false);
	}
}

float UAshenMonsterComponent::Bears(const UAshenKitComponent& Kit, bool bMagic) const
{
	float Share = Guarded > 0.f ? .6f : 1.f;
	if (Level > 0)
	{
		// Strength beyond what the floor asks for tells by its square root: it always helps, and never makes a floor nothing.
		const float Over = Kit.PlainBlow() / FMath::Max(Kit.FloorBlow(FloorLevel, true), .01f);
		Share *= Over > 1.f ? 1.f / FMath::Sqrt(Over) : 1.f;
		const int32 Gap = Level - Kit.HeroLevel();
		Share *= Gap > 0 ? FMath::Max(.6f, 1.f - .08f * FMath::Sqrt(float(Gap))) : 1.f;
		Share *= (bMagic ? Has(TEXT("Warded")) : Has(TEXT("Armoured"))) ? .7f : 1.f;
	}
	return Share;
}

float UAshenMonsterComponent::Bites(int32 HeroLevel) const
{
	if (Level <= 0)
	{
		return 1.f;
	}
	const int32 Gap = HeroLevel - Level;
	const float Share = Gap > 0 ? FMath::Max(.8f, 1.f - .08f * FMath::Sqrt(float(Gap))) : FMath::Min(1.6f, 1.f + .1f * FMath::Sqrt(float(-Gap)));
	const bool bLow = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")) < AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), 1.0) * .35;
	return Share * (bLow && Has(TEXT("Frenzied")) ? 1.4f : 1.f);
}

// ---- the hero, measured against the floor

float UAshenKitComponent::PlainBlow() const
{
	UAshenGame* Game = UAshenGame::Get(this);
	const FAshenTotals Gear = Game ? Game->Totals() : FAshenTotals();
	return Held().Damage * (1.f + Gear.Damage / 100.f) * (1.f + Gear.Crit / 100.f);
}

int32 UAshenKitComponent::HeroLevel() const
{
	UAshenGame* Game = UAshenGame::Get(this);
	return Game ? FMath::Max(Game->Hero().Level, 1) : 1;
}

float UAshenKitComponent::FloorBlow(int32 Level, bool bWhole) const
{
	// Somebody of that level in the ordinary gear of the floor where such people are met.
	const float Gear = 14.f * (1.f + .15f * (Level / 3.f));
	const float Fit = Held().Damage * (1.f + (8.f * (Level - 1) + 10.f + Gear) / 100.f) * 1.08f;
	return bWhole ? Fit : FMath::Min(Fit, FMath::Max(.35f * Fit, PlainBlow()));
}

float UAshenKitComponent::FloorHealth(int32 Level) const
{
	UAshenGame* Game = UAshenGame::Get(this);
	const float Base = Game ? Game->BaseHealth() : 10.f;
	const float Fit = Base * (1.f + (5.f * (Level - 1) + 2.5f * Level) / 80.f) + Base * .25f * (1.f + .15f * (Level / 3.f));
	return FMath::Min(Fit, FMath::Max(.35f * Fit, float(AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), Fit))));
}

void UAshenMonsterComponent::Dread(int32 Floor)
{
	// Never rolled: the one above all ranks. Three traits, a name, and the health of a great master.
	static const TCHAR* First[] = { TEXT("Vor"), TEXT("Ghal"), TEXT("Skar"), TEXT("Dra"), TEXT("Uth"), TEXT("Zar"), TEXT("Hroth"), TEXT("Nyx"), TEXT("Thul"), TEXT("Xar") };
	static const TCHAR* Second[] = { TEXT("gath"), TEXT("mok"), TEXT("vane"), TEXT("goth"), TEXT("zul"), TEXT("dren"), TEXT("kash"), TEXT("bane"), TEXT("esh"), TEXT("dun") };
	static const TCHAR* Third[] = { TEXT("the Unburied"), TEXT("Ash-Eater"), TEXT("the Hollow Crown"), TEXT("Marrowlord"), TEXT("the Last Howl"), TEXT("Gravebreaker"), TEXT("Night's Hunger"), TEXT("Worldscar"), TEXT("of the Ninth Seal"), TEXT("the Oathless") };
	bHunt = true;
	RankNo = 8;
	Above = 4;
	Level = FloorLevel + LevelBy[At(4)] + 2;
	for (const TCHAR* Each : { TEXT("Armoured"), TEXT("Warded"), TEXT("Frenzied") })
	{
		Traits.AddUnique(Each);
	}
	DisplayName = FString::Printf(TEXT("Lv %d  [%s] %s%s %s"), Level, AshenRanks::Letter(8), First[FMath::RandHelper(UE_ARRAY_COUNT(First))], Second[FMath::RandHelper(UE_ARRAY_COUNT(Second))], Third[FMath::RandHelper(UE_ARRAY_COUNT(Third))]);
	ChaseSpeed = FMath::Max(ChaseSpeed, 340.f);
	if (AActor* Monster = GetOwner())
	{
		// Grown where it stands, it would sink to the shins and stay there.
		const float Was = Monster->GetSimpleCollisionHalfHeight();
		Monster->SetActorScale3D(Monster->GetActorScale3D() * 1.35f);
		Monster->SetActorLocation(Monster->GetActorLocation() + FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight() - Was + 12.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
}
