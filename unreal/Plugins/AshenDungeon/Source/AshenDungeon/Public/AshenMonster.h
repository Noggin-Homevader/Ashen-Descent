#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "AshenMonster.generated.h"

class UAshenMonsterBody;
class UStaticMeshComponent;
class UTextRenderComponent;

/** What a monster fights with: chosen by race and role, as Ashen Descent arms them. */
struct FAshenMonsterArms
{
	/** The model in Packs/Weapons, or none for claws and teeth. */
	FString Mesh;
	bool bLeftHand = false;
	bool bUpright = false;
	bool bShield = false;
	bool bShootsArrows = false;
	float Damage = 1.f;
	/** Skeletons are called by what they carry. */
	FString Title;
};
FAshenMonsterArms AshenArmsFor(FName Race, FName Role, int32 Floor);

/**
 * What makes one enemy different from another: its name over its head, its colour, how hard it hits,
 * and for some roles a ranged shot or healing the others.
 */
/** What a kind of creature sounds like, and what it sounds like to strike. */
struct FAshenThroat
{
	const TCHAR* Voice;
	const TCHAR* Struck;
	float Loud;
	/** How long its stride is, and how heavy it treads: one for a man, nothing for what does not walk. */
	float Stride, Heavy;
	static const FAshenThroat& Of(FName Race);
};

UCLASS(ClassGroup = (Ashen))
class ASHENDUNGEON_API UAshenMonsterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** For testing: has it try what its kind is known for as soon as it may. */
	UFUNCTION(BlueprintCallable, Category = "Monster") void TryFeat() { UntilFeat = 0.f; }
	UFUNCTION(BlueprintPure, Category = "Monster") FVector GetHull() const { return Hull.IsValid ? Hull.GetExtent() : FVector::ZeroVector; }
	UFUNCTION(BlueprintPure, Category = "Monster") FString GetMark() const { return FString::Printf(TEXT("%s share %.2f taunt %.1f"), *GetNameSafe(Mark()), ThreatShare(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr), TauntLeft); }
	UFUNCTION(BlueprintCallable, Category = "Monster") void TryTaunt(AActor* Who, float Seconds) { Taunt(Who, Seconds); }

	UAshenMonsterComponent();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster") FString DisplayName;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster") FName Race;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster") FName Role;
	/** Multiplies the damage this enemy does. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster") float DamageScale = 1.f;

	FAshenMonsterArms Arms;
	/** The open place it lives in, which gives it its coat; none for the halls. */
	FName Homeland;
	/** A spell it is in the middle of, and how near an SS is to reeling: the screen shows both. */
	float ChantLeft = 0.f, ChantWhole = 0.f, Reel = 0.f, Stagger = 0.f;
	FString ChantName;
	/** Its element, when it is one of A.D's elemental kinds. */
	const struct FAshenKin* Kin = nullptr;
	/** Fire, frost or sparks about it. */
	void MindKin(float DeltaTime);
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Wisps;
	TArray<FVector4f> WispAt;
	float WispFor = 0.f;
	/** A slime's arm of gel, how long it has been thrown, and how flat it still is from coming down. */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Limb;
	float Lash = 0.f, Flat = 0.f;
	FLinearColor LumpHue = FLinearColor(0.1f, 0.55f, 0.16f);
	/** An ooze: a quivering body with a darker heart and two eyes, all one bouncing lump. */
	void Congeal(const FColor& Colour, float Feet, float Scale);
	UPROPERTY() TObjectPtr<USceneComponent> Lump;
	float Wobble = 0.f;
	/** A captain, an alpha or a mutant: bigger, tougher and worth more. */
	bool bLeads = false;
	// Threat: AshenThreat.cpp
	/** Somebody has angered it: by a blow, by mending a friend, or by a taunt. */
	void Anger(AActor* Who, float Much);
	/** For some seconds it can think of nobody else, and what it does to them is weaker for its rage. */
	void Taunt(AActor* Who, float Seconds);
	/** Whom it is after now: the hero unless somebody else has angered it more. */
	AActor* Mark() const;
	/** The hero's share of the threat of whoever has most, or of the next below them when that is the hero. */
	float ThreatShare(const AActor* Who) const;
	float TauntLeft = 0.f;
	/** The room its body takes up, about its own middle, before it is grown or shrunk: what can be struck. */
	FBox Hull = FBox(ForceInit);

	/** How fast a close fighter runs at the hero. */
	float ChaseSpeed = 300.f;

	/** Kept from walking and swinging, while something greater than itself has hold of it: a cast, or a fall. */
	bool bHeld = false;

	// Level and threat rank: AshenRanks.cpp
	int32 Level = 0;
	int32 RankNo = 0;
	/** How far above or below the floor's own rank it stands. */
	int32 Above = 0;
	int32 FloorLevel = 1;
	/** 0 for the common run, 1 for the master of a floor, 2 for a Guardian. */
	int32 Mastery = 0;
	TArray<FName> Traits;
	bool Has(const TCHAR* Trait) const { return Traits.Contains(Trait); }
	void Rank(int32 Floor, int32 Kind);
	void MindRank(float DeltaTime);
	/** Goes after a companion instead of the hero. False when it is the hero it wants. */
	bool MindThreat(float DeltaTime);
	TMap<TWeakObjectPtr<AActor>, float> Threat;
	TWeakObjectPtr<AActor> After, Taunter;
	float UntilBite = 1.f, BiteLeft = -1.f;
	/** What share of the hero's blow tells on it, and how hard its own tells on a hero of this level. */
	float Bears(const class UAshenKitComponent& Kit, bool bMagic) const;
	float Bites(int32 HeroLevel) const;
	bool bUnsized = false, bBurst = false;
	float Guarded = 0.f, UntilGuard = 3.f;
	/** It has given voice on seeing the hero, and how it goes about. */
	bool bCalled = false;
	float UntilCall = 0.f, Trodden = 0.f;
	/** What is left of a push: it slides along the ground and dies away. */
	FVector Shoved = FVector::ZeroVector;
	/** Its name is not written over its head. */
	bool bNameless = false;

	// Seconds left of each thing the hero's skills can do to it.
	float Stun = 0.f;
	float Slow = 0.f;
	float Root = 0.f;
	float Fear = 0.f;
	float Weak = 0.f;
	float Vulnerable = 0.f;
	/** How much more it takes while vulnerable, as a share. */
	float VulnerableBy = 0.f;
	float Burn = 0.f;
	float BurnPerSecond = 0.f;

	/** Paints the enemy and writes its name over it. */
	void Dress(const FColor& Colour);

	/** Plays a blow, on a model that can. */
	void Strike();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Close fighters run at the hero and swing, as in the web game. */
	void Fight(float DeltaTime);
	/** A crocodile's rush, and the roll if it catches hold. True while it is at it. */
	bool Lunge(float DeltaTime);
	/** Natural colours: which one goes by the animal and by where it lives. */
	void Coat(USceneComponent* Worn) const;
	float UntilLunge = 1.5f, Crouch = 0.f, Rush = 0.f, Roll = 0.f;
	FVector RushWay = FVector::ZeroVector;
	/** Archers and casters stand off. */
	void Skirmish();
	/** A brute's great blow: a ring on the ground, and then it lands. */
	void Heavy(float DeltaTime);
	float HeavyLeft = 0.f;
	int32 Blows = 0;
	float UntilPath = 0.f;
	bool bUnlaunched = false;
	bool bBroke = false;
	FVector HeavyAt = FVector::ZeroVector;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	/** Counts the hero's effects down, and does the burning. */
	void Suffer(float DeltaTime);
	float UntilBurn = 0.f;

	/** The great trick of its kind: seen coming on the ground, then done. True while it is at it. */
	bool Feat(float DeltaTime);
	void LandFeat();
	/** Ground marked to go off by itself, one after another. */
	struct FBlast { FVector At; float Radius, Left, Harm; };
	TArray<FBlast> Blasts;
	void Mark(const FVector& At, float Seconds, float Radius, float Harm);
	/** What its rank gives it: marked ground in its kind's own shape, spells that can be broken, a second wind, a name, helpers, and a stagger bar. True while it is busy with one. */
	bool Style(float DeltaTime);
	void Pattern(bool bSignature);
	float UntilStyle = 5.f, StyleLeft = 0.f, UntilErupt = 6.f, FoughtFor = 0.f;
	double WasHP = -1.0, ChantHP = 0.0;
	int32 Calls = 0;
	bool bSecond = false, bEnraged = false;
public:
	/** The hunt's quarry: SSS, and named. */
	bool bHunt = false;
	void Dread(int32 Floor);
private:
	int32 Trick = -1;
	/** Whether what it is about to do is a leap. */
	bool Leaping() const;
	float UntilFeat = 6.f, FeatLeft = 0.f, FeatRush = 0.f;
	FVector FeatAt = FVector::ZeroVector, FeatWay = FVector::ForwardVector;
	UPROPERTY() TObjectPtr<class AAshenOmen> Omen;
	/** The element of its magic. */
	FName Magic() const;
	/** A caster's rune is traced before the shot leaves. */
	float ShotLeft = 0.f;

	UPROPERTY() TObjectPtr<UTextRenderComponent> Label;
	float UntilAct = 2.f;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Model;
	bool bToppled = false;
	UPROPERTY() TObjectPtr<UAshenMonsterBody> Body;
};
