#include "AshenAura.h"
#include "AshenMeter.h"
#include "AshenKitComponent.h"
#include "AshenFlow.h"

#include "AshenCombat.h"
#include "AshenHeroBody.h"
#include "AshenMonster.h"
#include "AshenPet.h"
#include "AshenSave.h"
#include "AshenSigil.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "AshenTotem.h"
#include "AshenVoice.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

// Casting any skill of the web game's tree. Each kind of skill has one behaviour here; its numbers say how big,
// how hard and how long.

namespace
{
	/** Centimetres for one of the web game's distance units. */
	constexpr float Unit = 3.5f;
}

float UAshenKitComponent::Buff(FName Name) const
{
	const FVector2f* Found = Buffs.Find(Name);
	return Found ? Found->X : 0.f;
}

float UAshenKitComponent::CastOf(const FAshenTreeRow& Skill) const
{
	const UAshenGame* Game = UAshenGame::Get(this);
	const FString& Kind = Skill.Kind;
	if (!Game || Skill.Element.IsEmpty() || Skill.Element == TEXT("Blade") || Skill.Element == TEXT("Primal") || Skill.Cooldown <= 1.f || GaitOf(Skill) != EAshenGait::None)
	{
		return 0.f;
	}
	if (Kind == TEXT("summon")) return 1.2f;
	if (Kind == TEXT("revive")) return 2.f;
	const FName Class = const_cast<UAshenGame*>(Game)->Hero().HeroClass;
	const bool bCaster = Class == TEXT("Mage") || Class == TEXT("Necromancer") || Class == TEXT("Shaman");
	if (Kind == TEXT("storm") && !bCaster) return 0.8f;
	const bool bSpell = Kind == TEXT("proj") || Kind == TEXT("blast") || Kind == TEXT("storm") || Kind == TEXT("zone") || Kind == TEXT("wall") || Kind == TEXT("chain") || Kind == TEXT("nova") || Kind == TEXT("heal");
	return bCaster && bSpell ? FMath::Clamp(0.5f + 0.08f * Skill.Cooldown, 0.6f, 2.f) + (Skill.Tier >= 3 ? 0.3f : 0.f) : 0.f;
}

void UAshenKitComponent::BreakCast(const TCHAR* Why)
{
	if (CastPlace != INDEX_NONE)
	{
		CastPlace = INDEX_NONE;
		CastFor = 0.f;
		if (Why)
		{
			Say(Why);
		}
	}
}

bool UAshenKitComponent::UseSkill(int32 Place)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !AshenCombat::IsAlive(Hero) || !Game->Hero().Bar.IsValidIndex(Place))
	{
		return false;
	}
	const FAshenTreeRow* Skill = Game->SkillTree().Find(Game->Hero().Bar[Place]);
	if (!Skill || Waiting.FindRef(Game->Hero().Bar[Place]) > 0.f)
	{
		return false;
	}
	if (CastPlace != INDEX_NONE)
	{
		// One spell at a time; but a move breaks off the cast.
		if (GaitOf(*Skill) == EAshenGait::None)
		{
			return false;
		}
		BreakCast(nullptr);
	}
	const float Time = CastOf(*Skill);
	if (Time <= 0.f)
	{
		return Loose(Place);
	}
	if (AshenCombat::GetNumber(Hero, TEXT("CurrentMana")) < Skill->Mana)
	{
		Say(TEXT("Not enough mana"));
		return false;
	}
	// Mana and the wait are only paid when it goes.
	DrawNow();
	SheathWish = 0;
	Quiet = 0.f;
	CastPlace = Place;
	CastFor = CastWhole = Time;
	const FAshenLook Own = FAshenLook::Of(*Skill->Element);
	AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Rise, 70.f, Time, Hero, &Own);
	AshenVoice::Play(this, TEXT("cast_") + Skill->Element, 0.4f);
	return true;
}

bool UAshenKitComponent::Loose(int32 Place)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !AshenCombat::IsAlive(Hero) || !Game->Hero().Bar.IsValidIndex(Place))
	{
		return false;
	}
	const FName Id = Game->Hero().Bar[Place];
	const FAshenTreeRow* Found = Game->SkillTree().Find(Id);
	if (!Found || Waiting.FindRef(Id) > 0.f)
	{
		return false;
	}
	const FAshenTreeRow Skill = *Found;
	const double Mana = AshenCombat::GetNumber(Hero, TEXT("CurrentMana"));
	if (Mana < Skill.Mana)
	{
		Say(TEXT("Not enough mana"));
		return false;
	}
	const int32 Rank = FMath::Max(Game->Rank(Id), 1);
	DrawNow();
	SheathWish = 0;
	Quiet = 0.f;
	// A full gauge makes this one half as strong again, and lets the path's finisher loose.
	const bool bFull = Gauge >= 100.f;
	Empowered = bFull ? 0.6f : Empowered;
	if (!Cast_(Id, Skill, Rank))
	{
		return false;
	}
	const FString Voice = Skill.Element.IsEmpty() ? FString(TEXT("Arcane")) : Skill.Element;
	const bool bMends = Skill.Kind == TEXT("heal") || Skill.Kind == TEXT("regen") || Skill.Kind == TEXT("revive") || Skill.Kind == TEXT("mana");
	AshenVoice::Play(this, bMends ? FString(TEXT("heal")) : TEXT("cast_") + Voice, 0.75f);
	if ((Skill.Kind == TEXT("nova") && GaitOf(Skill) != EAshenGait::Slam) || Skill.Kind == TEXT("blast"))
	{
		// What it does is heard in its own element, and only once.
		AshenVoice::Play(this, TEXT("land_") + Voice, 0.7f);
	}
	if (bFull)
	{
		Gauge = 0.f;
		Finisher();
	}
	else
	{
		FillGauge(6.f);
	}
	ComboLeft = Combo > 0 ? 4.f : ComboLeft;
	AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), AshenCombat::GetNumber(Hero, TEXT("CurrentMana")) - Skill.Mana);
	// Each rank takes a hundredth off the wait, and Energy takes a little more.
	Waiting.Add(Id, Skill.Cooldown * (1.f - 0.01f * (Rank - 1)) * (1.f - Game->Totals().CooldownCut / 100.f));
	return true;
}

bool UAshenKitComponent::CastById(FName Id, int32 SkillRank)
{
	UAshenGame* Game = UAshenGame::Get(this);
	const FAshenTreeRow* Found = Game ? Game->SkillTree().Find(Id) : nullptr;
	if (!Found || !AshenCombat::IsAlive(GetOwner()))
	{
		return false;
	}
	const FAshenTreeRow Skill = *Found;
	return Cast_(Id, Skill, FMath::Max(SkillRank, 1));
}

FVector UAshenKitComponent::AimPoint(float Reach) const
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const FVector Forward = FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f).Vector();
	FVector At = Hero->GetActorLocation() + Forward * FMath::Min(Reach, 500.f);
	float Nearest = Reach;
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), Reach))
	{
		const FVector Toward = Enemy->GetActorLocation() - Hero->GetActorLocation();
		if (FVector::DotProduct(Forward, Toward.GetSafeNormal2D()) > 0.75f && Toward.Size2D() < Nearest)
		{
			Nearest = Toward.Size2D();
			At = Enemy->GetActorLocation();
		}
	}
	return At;
}

FString UAshenKitComponent::CountLooks()
{
	UAshenGame* Game = UAshenGame::Get(this);
	TMap<FString, FString> Seen;
	int32 Skills = 0;
	FString Twins;
	for (const TPair<FName, FAshenTreeRow>& Each : Game->SkillTree())
	{
		const FString& Kind = Each.Value.Kind;
		if (Kind.IsEmpty())
		{
			continue;
		}
		++Skills;
		FAshenLook Own = FAshenLook::Of(*Each.Value.Element);
		Own.Skill = Each.Key;
		Own.Tree = &Game->SkillTree();
		const EAshenSpell Spell = Kind == TEXT("arc") ? EAshenSpell::Slash : Kind == TEXT("proj") ? EAshenSpell::ShotTrail : Kind == TEXT("blast") || Kind == TEXT("storm") ? EAshenSpell::Strike
			: Kind == TEXT("zone") || Kind == TEXT("wall") ? EAshenSpell::Field : Kind == TEXT("chain") || Kind == TEXT("dash") ? EAshenSpell::Arc : Kind == TEXT("heal") || Kind == TEXT("regen") || Kind == TEXT("revive") ? EAshenSpell::Heal
			: Kind == TEXT("buff") || Kind == TEXT("mana") || Kind == TEXT("lust") || Kind == TEXT("ward") ? EAshenSpell::Rise : EAshenSpell::Nova;
		FString Sign = Kind.Left(4) + Each.Value.Element;
		for (const EAshenSpell One : { Spell, EAshenSpell::ShotBurst })
		{
			for (const AshenFlow::FLayer& Layer : AshenFlow::Compose(One, Own, 0.f, 1.f, FVector(400.0, 0.0, 0.0)))
			{
				Sign += Layer.Sign() + Layer.Hot.ToFColor(true).ToHex();
			}
		}
		if (const FString* Twin = Seen.Find(Sign))
		{
			Twins += *Twin + TEXT(" = ") + Each.Value.DisplayName + TEXT("; ");
		}
		Seen.Add(Sign, Each.Value.DisplayName);
	}
	return FString::Printf(TEXT("%d skills, %d looks. Alike: %s"), Skills, Seen.Num(), Twins.IsEmpty() ? TEXT("none") : *Twins);
}

void UAshenKitComponent::Burst(const FVector& At, const FAshenLook& Look) const
{
	AAshenSparks::Play(GetWorld(), At, EAshenSpell::ShotBurst, 0.f, 0.f, nullptr, &Look);
}

void UAshenKitComponent::Flash(const FVector& Centre, float Radius, const FAshenLook& Look) const
{
	AAshenSparks::Play(GetWorld(), Centre, EAshenSpell::Nova, Radius, 0.f, nullptr, &Look);
}

void UAshenKitComponent::Burst(const FVector& At, const FString& Element) const
{
	const FAshenLook Look = FAshenLook::Of(*Element);
	AAshenSparks::Play(GetWorld(), At, EAshenSpell::ShotBurst, 0.f, 0.f, nullptr, &Look);
}

void UAshenKitComponent::Flash(const FVector& Centre, float Radius, const FString& Element) const
{
	// A wave in the element's colours runs out as far as the skill reaches.
	const FAshenLook Look = FAshenLook::Of(*Element);
	AAshenSparks::Play(GetWorld(), Centre, EAshenSpell::Nova, Radius, 0.f, nullptr, &Look);
}

void UAshenKitComponent::Heal(float Amount)
{
	AActor* Hero = GetOwner();
	if (Amount <= 0.f || !AshenCombat::IsAlive(Hero))
	{
		return;
	}
	const double Now = AshenCombat::GetNumber(Hero, TEXT("Current HP"));
	const double MaxHP = AshenCombat::GetNumber(Hero, TEXT("Max HP"), Now);
	AshenCombat::SetNumber(Hero, TEXT("Current HP"), FMath::Min(Now + Amount, MaxHP));
	FAshenMeter::Of().Mend(Hero->GetActorLocation() + FVector(0.f, 0.f, 90.f), FMath::Min(Amount, MaxHP - Now), GetWorld()->GetTimeSeconds());
	// As in the web game: a real mend shows a burst of light, a trickle does not.
	if (FMath::Min(Amount, MaxHP - Now) >= MaxHP * 0.035)
	{
		AAshenAura::Heal(Hero, false, 1.1f);
	}
}

void UAshenKitComponent::Strike(ACharacter* Enemy, float Amount, const FAshenTreeRow& Skill)
{
	AActor* Hero = GetOwner();
	if (!Hero || !AshenCombat::IsAlive(Enemy))
	{
		return;
	}
	auto Has = [&Skill](const TCHAR* Name) { return Skill.Numbers.FindRef(Name); };
	UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>();
	const double HP = AshenCombat::GetNumber(Enemy, TEXT("Current HP"));
	const double Most = FMath::Max(AshenCombat::GetNumber(Enemy, TEXT("Max HP"), HP), 1.0);

	if (Amount > 0.f)
	{
		Amount = WithGear(Amount);
		if (UAshenGame* Game = UAshenGame::Get(this))
		{
			Amount *= 1.f + Game->Totals().Elements.FindRef(FName(*Skill.Element)) / 100.f;
		}
		// Finishers, and blows that punish a foe already in trouble.
		if (Has(TEXT("ex")) > 0.f && HP < Most * Has(TEXT("ex")))
		{
			Amount *= 2.f;
		}
		if (Monster && ((Has(TEXT("vsc")) && (Monster->Stun > 0.f || Monster->Slow > 0.f || Monster->Root > 0.f))
			|| (Has(TEXT("vsb")) && Monster->Burn > 0.f) || (Has(TEXT("vsm")) && Monster->Vulnerable > 0.f)))
		{
			Amount *= 2.f;
		}
		if (Has(TEXT("lk")) > 0.f && FMath::FRand() < Has(TEXT("lk")))
		{
			Amount *= 3.f;
			Say(TEXT("Lucky!"));
		}
		bMagicNow = !Skill.Element.IsEmpty() && Skill.Element != TEXT("Blade") && Skill.Element != TEXT("Primal");
		{
			FAshenCause By(Skill.DisplayName, FName(*Skill.Element));
			AshenCombat::Damage(Enemy, Amount, Hero);
		}
		bMagicNow = false;
		Heal(Amount * Buff(TEXT("lust")) / 100.f);
		Landed(Enemy, Amount);
	}
	if (!Monster)
	{
		return;
	}
	if (Has(TEXT("stn")) > 0.f)
	{
		Monster->Stun = FMath::Max(Monster->Stun, FMath::Min(Has(TEXT("stn")), 2.5f));
	}
	if (Has(TEXT("slow")) > 0.f)
	{
		Monster->Slow = FMath::Max(Monster->Slow, 3.f);
	}
	if (Has(TEXT("root")) > 0.f)
	{
		Monster->Root = FMath::Max(Monster->Root, Has(TEXT("root")));
	}
	if (Has(TEXT("weak")) > 0.f)
	{
		Monster->Weak = 5.f;
	}
	if (const float Holds = Has(TEXT("tnt")); Holds > 0.f)
	{
		Monster->Taunt(GetOwner(), Holds);
		FAshenMeter::Of().Word(Enemy->GetActorLocation() + FVector(0.f, 0.f, Enemy->GetSimpleCollisionHalfHeight() + 20.f), TEXT("Taunted!"), FLinearColor(1.f, 0.42f, 0.2f), GetWorld()->GetTimeSeconds());
	}
	if (Has(TEXT("vul")) > 0.f || Has(TEXT("md")) > 0.f)
	{
		Monster->Vulnerable = 8.f;
		Monster->VulnerableBy = Has(TEXT("md")) > 0.f ? Has(TEXT("md")) / 100.f : 0.15f;
	}
	// Bleeding, burning and poison all eat away a share of the blow over three seconds.
	if (Amount > 0.f && (Has(TEXT("brn")) || Has(TEXT("psn")) || Has(TEXT("bld")) || Has(TEXT("dot"))))
	{
		Monster->Burn = 3.f;
		Monster->BurnPerSecond = Amount * 0.2f;
	}
	if (Has(TEXT("kb")) > 0.f)
	{
		const FVector Away = (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
		AshenCombat::Shove(Enemy, Away, 720.f);
	}
}

bool UAshenKitComponent::Cast_(const FName Id, const FAshenTreeRow& Skill, int32 Rank)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	const FString& Kind = Skill.Kind;
	auto Has = [&Skill](const TCHAR* Name) { return Skill.Numbers.FindRef(Name); };

	// A blow's worth is the weapon's, a rank adds a twentieth, and a longer duration a fiftieth.
	const float Blow = FMath::Max(Held().Damage, 1.f);
	const float Damage = Skill.Power * Blow * (1.f + 0.05f * (Rank - 1));
	const float Lasts = Skill.Duration * (1.f + 0.02f * (Rank - 1));
	const float Radius = Skill.Radius * Unit;
	const float Strength = 1.f + 0.04f * (Rank - 1);

	const FRotator Aim = SkillAim();
	const FVector Here = Hero->GetActorLocation();
	// The skill's own look, which no other shares.
	FAshenLook Own = FAshenLook::Of(*Skill.Element);
	Own.Skill = Id;
	Own.Tree = &Game->SkillTree();
	Own.Way = Aim;
	const FVector Feet = Here - FVector(0.f, 0.f, Hero->GetSimpleCollisionHalfHeight());
	const double MaxHP = AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0);
	const double MaxMana = AshenCombat::GetNumber(Hero, TEXT("MaxMana"), 1.0);
	FActorSpawnParameters Parameters;
	Parameters.Instigator = Hero;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	auto Near = [Hero](const FVector& Centre, float Reach) { return AshenCombat::EnemiesNear(Hero, Centre, Reach); };
	auto Pose = [this, Hero, Aim]
	{
		Hero->SetActorRotation(Aim);
		if (HeroBody && HeroBody->IsDressed())
		{
			StopDrinking();
			Flourish = 0.f;
		}
		else if (Held().SwingAnimations.Num())
		{
			PlayAnimation(*Held().SwingAnimations[0], Held().Speed * 1.3f, 1);
		}
	};
	auto After = [this](float In, TFunction<void()> Do) { Later.Add({ In, MoveTemp(Do) }); };

	// The Ashen Runes are traced under whoever casts, in the design of that kind of spell.
	TArray<FName> Raises;
	Skill.Buffs.GetKeys(Raises);
	if (Kind == TEXT("lust") || Kind == TEXT("regen"))
	{
		Raises.Add(Kind == TEXT("lust") ? TEXT("lust") : TEXT("reg"));
	}
	const int32 Rung = Skill.Tier >= 3 ? 2 : Skill.Tier == 2 ? 1 : 0;
	const auto Trace = [&] { AAshenSigil::Cast(Hero, Kind, FName(*Skill.Element), Id.ToString(), Rung, 0.72f + 0.28f * Rung, Aim, Raises); };
	// What is called a totem is one: carved, planted and standing there.
	const bool bTotem = AAshenTotem::ModelFor(Skill.DisplayName) != nullptr && Kind != TEXT("arc");
	const auto Plant = [&](const FVector& At, float Reach, float Seconds) -> bool
	{
		FHitResult Below;
		const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Below, FVector(At.X, At.Y, Here.Z + 60.0), FVector(At.X, At.Y, Feet.Z - 260.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		return AAshenTotem::Plant(GetWorld(), bFloor ? FVector(Below.ImpactPoint) : FVector(At.X, At.Y, Feet.Z), Skill.DisplayName, Own, Reach, Seconds) != nullptr;
	};

	if (Feat(Id, Skill, Rank, Own, Aim, Damage))
	{
		return true;
	}
	if (Kind == TEXT("arc"))
	{
		Pose();
		const float Reach = FMath::Max(Radius, 220.f);
		const float Wide = FMath::Min(Has(TEXT("cone")) != 0.f ? Has(TEXT("cone")) : 0.25f, 0.5f);
		// One mark for one hit: those that strike twice or three times are seen to.
		const int32 Blows = FMath::Clamp(FMath::RoundToInt(Has(TEXT("rep"))), 1, 4);
		auto Blow_ = [this, Hero, Skill, Own, Damage, Reach, Wide, Aim, Blows](int32 Beat)
		{
			const FVector From = Hero->GetActorLocation();
			FAshenLook Look = Own;
			Look.Beat = Beat;
			AAshenSparks::Play(GetWorld(), From + Aim.Vector() * 45.f, EAshenSpell::Slash, Reach * 0.62f, 0.f, nullptr, &Look);
			for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, From, Reach))
			{
				if (FVector::DotProduct(Aim.Vector(), (Enemy->GetActorLocation() - From).GetSafeNormal2D()) > Wide)
				{
					Strike(Enemy, Damage / Blows, Skill);
					AAshenSparks::Play(GetWorld(), Enemy->GetActorLocation() + FVector(0.f, 0.f, 25.f), EAshenSpell::HitSpark, 95.f, 0.f, nullptr, &Look);
				}
			}
		};
		Blow_(0);
		for (int32 Beat = 1; Beat < Blows; ++Beat)
		{
			After(Beat * FMath::Clamp(Has(TEXT("rd")), 0.16f, 0.3f), [Blow_, Beat] { Blow_(Beat); });
		}
	}
	else if (Kind == TEXT("nova"))
	{
		Pose();
		const float Reach = FMath::Max(Radius, 260.f);
		auto Ring = [this, Hero, Skill, Own, Damage, Reach](int32 Beat)
		{
			for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), Reach))
			{
				Strike(Enemy, Damage, Skill);
			}
			FAshenLook Look = Own;
			Look.Beat = Beat;
			Flash(Hero->GetActorLocation(), Reach, Look);
		};
		if (bTotem)
		{
			Plant(Here + Aim.Vector() * 170.f, Reach, 7.f);
		}
		Ring(0);
		for (int32 Again = 1; Again < FMath::RoundToInt(Has(TEXT("rep"))); ++Again)
		{
			After(Again * FMath::Max(Has(TEXT("rd")), 0.25f), [Ring, Again] { Ring(Again); });
		}
	}
	else if (Kind == TEXT("blast"))
	{
		Pose();
		const FVector At = AimPoint(1400.f);
		const float Reach = FMath::Max(Radius, 250.f);
		for (ACharacter* Enemy : Near(At, Reach))
		{
			Strike(Enemy, Damage, Skill);
		}
		const FAshenLook& Look = Own;
		AAshenSparks::Play(GetWorld(), At, EAshenSpell::Strike, Reach * 0.8f, 0.f, nullptr, &Look);
	}
	else if (Kind == TEXT("proj"))
	{
		Pose();
		const int32 Count = FMath::Clamp(FMath::RoundToInt(FMath::Max(Has(TEXT("cnt")), 1.f)), 1, 8);
		const FVector Mark = AimPoint(1600.f);
		const float Yaw = (Mark - Here).Rotation().Yaw;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FRotator Way((Mark - Here).Rotation().Pitch, Yaw + (Index - (Count - 1) / 2.f) * 9.f, 0.f);
			const FTransform At(Way, Here + FVector(0.f, 0.f, 20.f) + Way.Vector() * 70.f);
			if (AAshenBolt* Bolt = GetWorld()->SpawnActorDeferred<AAshenBolt>(AAshenBolt::StaticClass(), At, Hero, Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				Bolt->bCast = true;
				Bolt->Look = Own;
				Bolt->Speed = 1900.f;
				Bolt->Range = 1800.f;
				Bolt->bPierce = Has(TEXT("pierce")) > 0.f;
				Bolt->OnHit = [this, Skill, Damage](ACharacter* Enemy)
				{
					Strike(Enemy, Damage, Skill);
					AshenVoice::PlayAt(this, TEXT("land_") + (Skill.Element.IsEmpty() ? FString(TEXT("Arcane")) : Skill.Element), Enemy->GetActorLocation(), 0.45f);
					// Some shots burst where they land.
					if (Skill.Numbers.FindRef(TEXT("boom")) > 0.f)
					{
						for (ACharacter* Other : AshenCombat::EnemiesNear(GetOwner(), Enemy->GetActorLocation(), 250.f))
						{
							Strike(Other, Damage * 0.6f, Skill);
						}
					}
				};
				Bolt->FinishSpawning(At);
			}
		}
	}
	else if (Kind == TEXT("chain"))
	{
		Pose();
		TArray<ACharacter*> Left = Near(Here, 1400.f);
		FVector From = AimPoint(1400.f);
		int32 Jumps = 1 + FMath::Max(FMath::RoundToInt(Has(TEXT("jp"))), 2);
		float Power = Damage;
		float Reach = 1400.f;
		FVector Last = Here + Aim.Vector() * 50.f + FVector(0.f, 0.f, 30.f);
		while (Jumps-- > 0 && Left.Num())
		{
			int32 Best = INDEX_NONE;
			for (int32 Index = 0; Index < Left.Num(); ++Index)
			{
				const float Distance = AshenCombat::Gap(Left[Index], From);
				if (Distance < Reach && (Best == INDEX_NONE || Distance < AshenCombat::Gap(Left[Best], From)))
				{
					Best = Index;
				}
			}
			if (Best == INDEX_NONE)
			{
				break;
			}
			From = Left[Best]->GetActorLocation();
			Strike(Left[Best], Power, Skill);
			AAshenSparks::Line(GetWorld(), Last, From, Own);
			Last = From;
			Burst(From, Own);
			Left.RemoveAtSwap(Best);
			Power *= 0.85f;
			Reach = 600.f;
		}
	}
	else if (Kind == TEXT("zone") || Kind == TEXT("wall"))
	{
		Pose();
		const bool bWall = Kind == TEXT("wall");
		const FVector At = bWall ? Here + Aim.Vector() * 300.f : AimPoint(1000.f);
		const float Reach = bWall ? FMath::Max(Has(TEXT("w")) * Unit * 0.6f, 180.f) : FMath::Max(Radius, 250.f);
		const float Life = FMath::Max(Lasts, 3.f);
		// Laid on whatever floor is there: it may lie higher or lower than the one stood on.
		FHitResult Under;
		const bool bFound = GetWorld()->LineTraceSingleByObjectType(Under, FVector(At.X, At.Y, Feet.Z + 170.0), FVector(At.X, At.Y, Feet.Z - 260.0), FCollisionObjectQueryParams(ECC_WorldStatic));
		const FVector Ground(At.X, At.Y, (bFound && !Under.bStartPenetrating ? Under.ImpactPoint.Z : Feet.Z) + 3.f);
		const FAshenLook& Look = Own;
		if (AAshenZone* Disc = AshenFlow::Ready() ? nullptr : GetWorld()->SpawnActor<AAshenZone>(Ground, Aim, Parameters))
		{
			Disc->Setup(Reach, 0.f, 0.5f, Life, Look.Main * 0.15f);
		}
		// Burning ground has its own flames; other elements keep their ground charged in their own way.
		if (!bTotem || !AAshenTotem::Plant(GetWorld(), Ground, Skill.DisplayName, Own, Reach, Life))
		{
			AAshenSparks::Play(GetWorld(), Ground + FVector(0.f, 0.f, 5.f), EAshenSpell::Field, Reach, Life, nullptr, &Look);
		}
		for (float When = 0.f; When < Life; When += 0.5f)
		{
			auto Tick = [this, Hero, Skill, Damage, Ground, Reach, bWall]
			{
				for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Ground, Reach))
				{
					Strike(Enemy, Damage * 0.3f, Skill);
					if (bWall)
					{
						if (UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>())
						{
							Monster->Slow = FMath::Max(Monster->Slow, 1.f);
						}
					}
				}
			};
			After(When, Tick);
		}
	}
	else if (Kind == TEXT("storm"))
	{
		Pose();
		const FVector Centre = AimPoint(1000.f);
		const float Reach = FMath::Max(Radius, 450.f);
		const float Each = FMath::Max(Has(TEXT("r2")) * Unit, 200.f);
		const int32 Count = FMath::Clamp(FMath::RoundToInt(FMath::Max(Has(TEXT("sn")), 6.f)), 1, 30);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			After(Index * FMath::Max(Lasts, 3.f) / Count, [this, Hero, Skill, Own, Damage, Centre, Reach, Each]
			{
				// Most strikes seek a foe; the rest fall anywhere in the circle.
				const TArray<ACharacter*> Within = AshenCombat::EnemiesNear(Hero, Centre, Reach);
				const FVector At = Within.Num() && FMath::FRand() < 0.7f ? Within[FMath::RandHelper(Within.Num())]->GetActorLocation()
					: Centre + FVector(FMath::FRandRange(-Reach, Reach), FMath::FRandRange(-Reach, Reach), 0.f) * 0.7f;
				for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, At, Each))
				{
					Strike(Enemy, Damage * 0.5f, Skill);
				}
				const FAshenLook& Look = Own;
				AAshenSparks::Play(GetWorld(), At, EAshenSpell::Strike, 0.f, 0.f, nullptr, &Look);
				AshenVoice::PlayAt(this, TEXT("land_") + (Skill.Element.IsEmpty() ? FString(TEXT("Arcane")) : Skill.Element), At, 0.4f);
			});
		}
	}
	else if (Kind == TEXT("heal") || Kind == TEXT("revive"))
	{
		// Alone there is no one to raise, so it mends the caster.
		const float Share = Kind == TEXT("revive") ? 0.5f : FMath::Min(Has(TEXT("f")) * Strength, 1.f);
		if (AshenCombat::GetNumber(Hero, TEXT("Current HP")) >= MaxHP)
		{
			Say(TEXT("Already at full health"));
			return false;
		}
		Heal(MaxHP * Share);
		if (bTotem)
		{
			Plant(Here + Aim.Vector() * 170.f, 420.f, 8.f);
		}
		AAshenSparks::Play(GetWorld(), Here, EAshenSpell::Heal, 95.f, 1.1f, Hero, &Own);
			}
	else if (Kind == TEXT("regen"))
	{
		RegenLeft = FMath::Max(Lasts, 4.f);
		// Up to half the health over the whole time at the first rank.
		RegenPerSecond = MaxHP * FMath::Min(FMath::Max(Has(TEXT("hp")), 0.04f) * Strength, 0.5f / RegenLeft * Strength);
		AAshenAura::Heal(Hero, true, RegenLeft);
		AAshenSparks::Play(GetWorld(), Here, EAshenSpell::Heal, 80.f, RegenLeft, Hero, &Own);
	}
	else if (Kind == TEXT("mana"))
	{
		const double Now = AshenCombat::GetNumber(Hero, TEXT("CurrentMana"));
		AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), FMath::Min(Now + MaxMana * FMath::Max(Has(TEXT("mf")), 0.2f) * Strength, MaxMana));
		AAshenSparks::Play(GetWorld(), Here, EAshenSpell::Rise, 0.f, 0.9f, Hero, &Own);
	}
	else if (Kind == TEXT("ward"))
	{
		ShieldTime = FMath::Max(Lasts, 4.f);
		Shield = MaxHP * 0.3f * FMath::Max(Has(TEXT("wm")), 0.6f) * Strength;
		if (IsValid(Barrier))
		{
			Barrier->Stop();
		}
		Barrier = AAshenAura::Ward(Hero, FName(*Skill.Element), ShieldTime);
		FAshenMeter::Of().Gave.Add(TEXT("ward"), Id);
		AAshenSparks::Play(GetWorld(), Here, EAshenSpell::Rise, 85.f, 0.8f, Hero, &Own);
	}
	else if (Kind == TEXT("bar"))
	{
		GuardLeft = FMath::Max(Lasts, 4.f);
		FAshenMeter::Of().Gave.Add(TEXT("guard"), Id);
		GuardCut = FMath::Min(Has(TEXT("red")) + 0.004f * (Rank - 1), 0.85f);
		if (!bTotem || !Plant(Here + Aim.Vector() * 150.f, 340.f, GuardLeft))
		{
			AAshenAura::Dome(Hero, FName(*Skill.Element), GuardLeft);
			Flash(Here, 140.f, Own);
		}
	}
	else if (Kind == TEXT("buff") || Kind == TEXT("lust"))
	{
		const float Time = FMath::Max(Lasts, 6.f);
		for (const TPair<FName, float>& Each : Skill.Buffs)
		{
			Buffs.Add(Each.Key, FVector2f(Each.Value * Strength, Time));
			FAshenMeter::Of().Gave.Add(Each.Key, Id);
		}
		if (Kind == TEXT("lust"))
		{
			Buffs.Add(TEXT("lust"), FVector2f(12.f * Strength, Time));
			FAshenMeter::Of().Gave.Add(TEXT("lust"), Id);
		}
		const FAshenLook& Look = Own;
		if (bTotem)
		{
			Plant(Here + Aim.Vector() * 170.f, 380.f, FMath::Min(Time, 14.f));
		}
		AAshenSparks::Play(GetWorld(), Here, EAshenSpell::Rise, 0.f, 1.2f, Hero, &Look);
	}
	else if (Kind == TEXT("fear"))
	{
		Pose();
		for (ACharacter* Enemy : Near(Here, 600.f))
		{
			if (UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>())
			{
				Monster->Fear = 3.f * Strength;
			}
		}
		Flash(Here, 500.f, Own);
	}
	else if (Kind == TEXT("ensn"))
	{
		Pose();
		const bool bRound = Has(TEXT("self")) > 0.f;
		const FVector At = bRound ? Here : AimPoint(1000.f);
		const float Reach = FMath::Max(Radius, 350.f);
		for (ACharacter* Enemy : Near(At, Reach))
		{
			Strike(Enemy, Damage, Skill);
			if (UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>(); Monster && Has(TEXT("root")) <= 0.f)
			{
				Monster->Root = 2.5f;
			}
		}
		Flash(At, Reach, Own);
	}
	else if (Kind == TEXT("mark"))
	{
		// The hunter's rune, written on the ground where they stand: whoever is in it takes more harm.
		Pose();
		FVector At = AimPoint(1400.f);
		if (Near(At, 120.f).IsEmpty())
		{
			TArray<ACharacter*> Close = Near(Here, 1400.f);
			Close.Sort([Here](const ACharacter& A, const ACharacter& B) { return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here); });
			At = Close.Num() ? Close[0]->GetActorLocation() : Here + Aim.Vector() * 130.f * Unit;
		}
		const float Reach = FMath::Clamp(Has(TEXT("mr")) * 0.6f, 90.f, 150.f) * Unit;
		FHitResult Below;
		const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Below, At + FVector(0.f, 0.f, 40.f), At - FVector(0.f, 0.f, 420.f), FCollisionObjectQueryParams(ECC_WorldStatic));
		AAshenSigil::Mark(GetWorld(), (bFloor ? FVector(Below.ImpactPoint) : FVector(At.X, At.Y, Feet.Z)) + FVector(0.f, 0.f, 5.f), Reach, FMath::Max(Has(TEXT("md")), 8.f) + 2.f, Has(TEXT("weak")) > 0.f || Skill.DisplayName.Contains(TEXT("Death")), 0.3f);
		for (ACharacter* Enemy : Near(At, Reach))
		{
			Strike(Enemy, 0.f, Skill);
		}
	}
	else if (Kind == TEXT("summon"))
	{
		// The companions there are models for stand in for the web game's many kinds.
		const FString& Called = Skill.Summon;
		const FName Beast = Called.Contains(TEXT("wolf")) ? TEXT("wolf") : Called.Contains(TEXT("bear")) ? TEXT("bear") : TEXT("abom");
		const TCHAR* Model = Called.StartsWith(TEXT("sk")) ? TEXT("skel") : Called == TEXT("felem") ? TEXT("golem") : Called == TEXT("guardian") ? TEXT("wraith")
			: Called == TEXT("treant") ? TEXT("golem") : Called == TEXT("decoy") || Called == TEXT("clone") ? TEXT("cult") : nullptr;
		const int32 Count = FMath::Clamp(FMath::RoundToInt(FMath::Max(Has(TEXT("cnt")), 1.f)), 1, 8);
		const float Life = FMath::Max(Has(TEXT("life")), 15.f) * (1.f + 0.03f * (Rank - 1));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector At = Here + Aim.RotateVector(FVector(150.f, (Index - (Count - 1) / 2.f) * (Count > 4 ? 110.f : 165.f), 0.f));
			if (AAshenPet* Ally = GetWorld()->SpawnActor<AAshenPet>(At, Aim, Parameters))
			{
				Ally->Setup(Beast, Model, Skill.DisplayName);
				Ally->Guise(FName(*Called), FName(*Skill.Element));
				Ally->SetLifeSpan(Life);
				AAshenSparks::Play(GetWorld(), At - FVector(0.f, 0.f, 70.f), EAshenSpell::Rise, 60.f, 0.7f, nullptr, &Own);
			}
		}
	}
	else
	{
		return false;
	}
	Trace();
	Say(Skill.DisplayName);
	Lesson(5);
	return true;
}
