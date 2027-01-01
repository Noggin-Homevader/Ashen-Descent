#pragma once

#include "CoreMinimal.h"
#include "AshenMoves.h"
#include "Components/ActorComponent.h"
#include "AshenData.h"
#include "AshenSparks.h"
#include "AshenKitComponent.generated.h"

class ACharacter;
class AAshenPet;
class UAshenHeroBody;
class SWidget;
class SAshenHud;
class UAnimMontage;
enum class EAshenPage : uint8;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class UStaticMeshComponent;

/**
 * The hero's test kit, on the web game's keys: weapon combos on left click, block on right click, skills on 1-5,
 * potions on Q / E, F to use a place in town and I for the bag. Z swaps weapon, X the off-hand shield.
 * It reads and writes the health and mana variables of the Blueprint combat character.
 */
/** How a skill moves the one who uses it. */
enum class EAshenGait : uint8 { None, Leap, LeapAway, SlipAway, Glide, Blink, Charge, Run, Slam, Whirl, Dance, Overhead };

UCLASS(ClassGroup = (Ashen), meta = (BlueprintSpawnableComponent))
class ASHENDUNGEON_API UAshenKitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAshenKitComponent();

	virtual void BeginPlay() override;

	/** Returns the damage that gets through the block and the shield. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	float FilterDamage(float Damage, AActor* Causer);

	/** Kilogrammes: the body, what it wears and the shield it carries, and how firmly its calling stands. */
	UFUNCTION(BlueprintPure, Category = "Ashen")
	float Weight() const;
	/** Driven back along the ground at this speed, dying away. */
	void Jolt(const FVector& Speed);

	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void SetBlocking(bool bNewBlocking);

	/** Casts any skill of the tree at once, free, for trying them out. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	bool CastById(FName Id, int32 SkillRank);

	/** Uses the skill in this place on the bar, 0 to 9. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	bool UseSkill(int32 Skill);
	/** Lets it loose, once whatever casting it needs is done. */
	bool Loose(int32 Place);
	/** How long a skill is cast before it goes, as A.D has it: nothing for blows, blessings and moves. */
	float CastOf(const struct FAshenTreeRow& Skill) const;
	void BreakCast(const TCHAR* Why);
	int32 CastPlace = INDEX_NONE;
	float CastFor = 0.f, CastWhole = 0.f;

	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void SetWeapon(int32 Index);

	UFUNCTION(BlueprintPure, Category = "Ashen")
	int32 GetWeapon() const { return Weapon; }

	/** Applies the chosen character: health, mana, speed and the worn weapon. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void RefreshHero(bool bRestore);

	/** Opens a menu: 0 heroes, 1 merchant, 2 stash, 3 gear, 4 dungeon gate. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void OpenPage(int32 Page);
	/** For testing: any shop at any of its pages. */
	/** For testing: presses something in the shop window that is open. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString TradePoke(const FString& What);
	/** For testing the table: "at skarn", "at T1", "zoom 160", "plan ash"; the open map answers. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString TablePoke(const FString& What);
	/** For testing: how a skill moves, and what has been heard lately. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString TryGait(FName Skill);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Heard() const;
	UFUNCTION(BlueprintCallable, Category = "Ashen") void OpenTrade(FName Shop, const FString& Tab) { OpenShop = Shop; OpenAt = Tab; OpenPage(100); }

	/** For testing the opening menus: 0 title, 1 vault, 2 shaping a hero, 3 choosing a calling. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void ShowDoor(int32 Door, const FAshenPerson& Person, FName Calling);

	/** Opens the book: 0 character, 1 satchel, 2 skills. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void OpenFolio(int32 Chapter);

	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void CloseScreen();

	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void EnterDungeon(int32 Floor);

	/** Off to one of the raids, to scout it or to fight it at its full strength. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void EnterRaid(FName Raid, int32 Tier);
	/** For testing: how the fishing stands: its stage, the hook, the light and how much is won. */
	UFUNCTION(BlueprintPure, Category = "Kit") FString DescribeWork() const { return FString::Printf(TEXT("%d %.3f %.3f %.3f"), Angling, FishPos, FishZone, FishGot); }
	/** Shakes the picture, if that is wanted: 1 is a great deal. */
	void Shake(float Hard);
	/** About how much the hero deals in a second of fighting, as they are now. */
	UFUNCTION(BlueprintPure, Category = "Ashen")
	float Pace() const;
	/** Words that come up over the world for a few seconds. */
	void ShowCard(const FString& Heading, const FString& Under);
	/** The Last Ember burns out, and the hero stands up where they fell. */
	void Rise();
	/** One of a new hero's first steps was taken. */
	void Lesson(int32 Step);

	/** Through a shop's door, by its id; none is back out to the street. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void StepThrough(FName Shop);

	/** Words for the player, above the skill bar, for a few seconds. */
	void Tell(const FString& Message, float Seconds = 5.f) const;
	/** Slowed to a crawl for this many seconds, as by a crocodile's hold. */
	/** Burns, venom and acid: so much a second, for so long. */
	void Afflict(FName What, float PerSecond, float Seconds);
	/** Harm that no block or dodge turns, and that never kills outright. */
	void Sting(float Amount);
	/** A blessing from somebody else. */
	void Bless(FName What, float Much, float Seconds) { FVector2f& Own = Buffs.FindOrAdd(What); Own = FVector2f(FMath::Max(Own.X, Much), FMath::Max(Own.Y, Seconds)); }
	TMap<FName, FVector2f> Ails;
	float UntilSting = 0.6f;
	void Drag(float Seconds) { Dragged = FMath::Max(Dragged, Seconds); }
	float Dragged = 0.f;
	/** How far the eye has risen over the shoulder, for want of room behind. */
	float EyeLift = 0.f;
	/** Where the hero has walked of late, and how long they have pushed without getting anywhere: whoever is caught on something can step free. */
	TArray<FVector> Trail;
	FVector PushedAt = FVector::ZeroVector;
	float PushFor = 0.f;
	bool StepFree();
	/** What F was last said to do. */
	FString ShownPrompt;

	/** What F does here. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void Interact();

	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void DrinkPotion(bool bMana);

	/** Brings the companions to the hero's side. */
	void GatherCompany();
	/** Draws the weapon, or puts it away. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void ToggleSheath();
	UFUNCTION(BlueprintPure, Category = "Ashen")
	bool IsSheathed() const { return bAway; }

	/** Everything the hero and their company deal is counted here, for the meter. */
	void Tally(float Amount, class AActor* Enemy);
	/** How full the path's gauge is, 0 to 100. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void FillGauge(float Amount);
	/** Reads a Return Scroll: two and a half seconds, broken by a blow. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void ReturnToTown();

	/** How many skills there are, how many looks, and any two that would look alike: for tests. */
	UFUNCTION(BlueprintCallable, Category = "Kit")
	FString CountLooks();

	/** Changes one option for now, without keeping it; a key when Key is given. For tests. */
	UFUNCTION(BlueprintCallable, Category = "Kit")
	void TryOption(const FString& Name, float Value, const FString& Key);

	/** A.D's Options window, at one of its tabs. */
	UFUNCTION(BlueprintCallable, Category = "Kit")
	void OpenOptions(int32 Tab);

	UFUNCTION(BlueprintPure, Category = "Ashen")
	float GetShield() const { return Shield; }


	UFUNCTION(BlueprintPure, Category = "Ashen")
	bool HasShieldEquipped() const { return bShieldEquipped; }

	/** Swings the weapon; pressed again during a swing it queues the next one of the combo. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void Attack();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void BindInput();
	void StartBlock() { SetBlocking(true); }
	void StopBlock() { SetBlocking(false); }
	void SkillKey(int32 Skill) { UseSkill(Skill); }
	/** Builds what is held, worn at the hip and slung on the back, in hand or put away. */
	void DressArms();
	/** What is in the hands that are to be dressed. */
	const struct FAshenItem* Carries(FName Slot) const;
	UStaticMeshComponent* Hang(UStaticMesh* Mesh, USceneComponent* From, const FTransform& At);
	/** The scabbard the hero had made, cut to a blade this long. */
	void HangScabbard(const TCHAR* Cut, FName Place, float Length);
	/** Puts the weapon away when there is nothing to fight, and draws it when there is. */
	void MindSheath(float DeltaTime);
	void StandClear(float DeltaTime);
	/** Holding the key lets the pointer out, to press what is on the screen. */
	void FreePointer();
	void KeepPointer();
	/** Has the weapon in hand at once. */
	void DrawNow();
	void Stow(bool bPutAway);
	/** The bow's string, bent to the drawing hand. */
	void PlaceString();
	/** What the hero's gear does to an enemy it has just hurt. */
	void Landed(ACharacter* Enemy, float Dealt);
	/** The finisher of the hero's path, let loose with a full gauge. */
	void Finisher();
	/** Potions, tonics and scrolls used from the bag. */
	void TakeSupplies(float DeltaTime);
	/** Looking after quests, gathering and what F finds on a dungeon floor. */
	class AAshenFloor* Floor() const;
	UPROPERTY(Transient) mutable TWeakObjectPtr<class AAshenFloor> FloorSeen;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Carried;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Strings;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bow;
	bool bAway = true;
	bool bStowTo = false;
	/** Seconds into drawing or putting away; negative when neither. */
	float Stowing = -1.f;
	/** The weapon rides on the back, not at the hip. */
	bool bOnBack = false;
	bool bWasRolling = false;
	/** Until when nothing can hurt the hero, after rising. */
	double Risen = 0.0;
	float Walked = 0.f, UntilLesson = 2.f;
	FVector WalkedFrom = FVector::ZeroVector;
	void GuideTick(float DeltaTime);
	bool bStrikeWhenDrawn = false;
	float Quiet = 0.f;
	/** The player's own word on it, from the Z key, until the next fight or peace. */
	int32 SheathWish = 0;

	/** The chain of plain attacks: opener, follow-up, finisher. */
	int32 Combo = 0;
	float ComboLeft = 0.f;
	float Gauge = 0.f;
	float Empowered = 0.f;
	double GaugeHP = 0.0;
	float Reading = -1.f;
	double ReadHP = 0.0;
	/** What was dealt lately, for the meter: seconds and amounts. */
	TArray<FVector2f> Dealt;
	float FightFor = 0.f;
	TWeakObjectPtr<AActor> LastFoe;
	float FoeFor = 0.f;
	/** Gathering: seconds spent at a node. */
	float Gathering = -1.f;
	void GatherTick(float DeltaTime);
	void StartSwing(int32 Step);
	/** Tells the body what the arms are doing this frame. */
	void PoseArms(float DeltaTime);
	/** Puts the flask away. */
	void StopDrinking();
	void StrikeNow();
	/** Looses the held staff's or wand's shot where the camera looks, bending to an enemy close to that line. */
	void CastShot();
	/** The element the held staff or wand casts, from the named item or the hero's class. */
	FAshenLook CastLook() const;
	void StopAnimation(float BlendOut);
	void PlayAnimation(const TCHAR* Name, float Rate, int32 Loops);
	UStaticMeshComponent* AddPiece(const TCHAR* Shape, FName Socket, const FVector& Location, const FRotator& Rotation,
		const FVector& Scale, const FLinearColor& Color);
public:
	void Say(const FString& Message) const;
private:
	void UpdateHud(float DeltaTime);
	void Zoom(float Step);
	void ZoomKey(int32 Step) { Zoom(Step * 80.f); }
	/** Eases the camera to the distance asked for. */
	void EaseCamera(float DeltaTime);
	void BindKeys(class UEnhancedInputComponent* Input, class UEnhancedInputLocalPlayerSubsystem* Subsystem);
	void MoveKeys(class UEnhancedInputLocalPlayerSubsystem* Subsystem);
	void Rekey();
	UFUNCTION(BlueprintCallable, Category = "Ashen") void Flip(int32 What);
	FRotator SkillAim() const;
	void MarkAim();
	/** Laid on the ground where a skill would go. */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> AimMark;
	FVector MarkAt = FVector::ZeroVector;
	FRotator LastLook = FRotator::ZeroRotator;
	float Behind = 0.016f;
	float Eased = 1.f;
	float Drawn = -1.f;
	float Shaking = 0.f;

	/** Work of the hands: a tool in the grip, a bar on the screen, and practice when it is done. */
	void WorkTick(float DeltaTime);
	void TakeTool(const TCHAR* Model);
	void PutToolBy();
	bool CastLine();
	void PullLine();
	void EndFishing(const FString& Why);
	void Fish(float DeltaTime);
	class AAshenCourt* Court() const;
	/** 0 ore, 1 timber, 2 herbs, 3 fishing; none when idle. */
	int32 Working_ = INDEX_NONE;
	/** Which place in the court, when it is there. */
	int32 CourtPlace = INDEX_NONE;
	FString WorkName;
	FName WorkGives;
	int32 WorkRank = 1;
	float WorkFor = 0.f, WorkTakes = 2.4f, UntilKnock = 0.f;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Tool;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Float;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Line_;
	/** 1 the line is out, 2 a bite, 3 bringing it in. */
	int32 Angling = 0;
	bool bRichWater = false;
	FVector FloatAt = FVector::ZeroVector, FishedFrom = FVector::ZeroVector;
	FName Hooked;
	float FishFor = 0.f, FishWait = 4.f, FishGot = .32f, FishPos = .35f, FishPace = 0.f, FishZone = .5f, FishWide = .15f, FishSeed = 0.f, LiftLeft = 0.f, CastFor_ = 0.f;
	int32 FishRank = 0;
	double WaterLooked = -1.0;
	FVector WaterSeen = FVector::ZeroVector;
	bool bWaterSeen = false, bRichSeen = false;
	/** The tab a bench opens its page at. */
	FString OpenAt;
	FName OpenShop;
	/** The template's keys, and the copies standing in for them. */
	UPROPERTY() TMap<TObjectPtr<UInputMappingContext>, TObjectPtr<UInputMappingContext>> Moved;
	bool bCameraSet = false;

	TSharedPtr<SAshenHud> Hud;
	TSharedPtr<class SWidget> Corner;
	mutable FString Toast;
	mutable float ToastLeft = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> Actions;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Mapping;

	/** Something a skill still has to do: the later strikes of a storm or a repeating nova. */
	struct FLater
	{
		float In = 0.f;
		TFunction<void()> Do;
	};
	TArray<FLater> Later;
	/** Bonuses in force, by the web game's short names: percent and seconds left. */
	TMap<FName, FVector2f> Buffs;
	UPROPERTY(Transient) TObjectPtr<class AAshenSigil> BlessedBy;
	float Buff(FName Name) const;
	/** Cuts incoming damage by this share while it lasts. */
	float GuardCut = 0.f;
	float GuardLeft = 0.f;
	float RegenPerSecond = 0.f;
	float RegenLeft = 0.f;
	float ManaRegenOwed = 0.f;
	FVector Shoved = FVector::ZeroVector;
	bool bUnlaunched = false;
	/** Seconds since the last knock that moved the hero, so that a pack cannot juggle anybody. */
	float SinceJolt = 9.f;
	/** Seconds until each skill can be used again. */
	TMap<FName, float> Waiting;
	int32 SeenLevel = 0;

	bool Cast_(const FName Id, const FAshenTreeRow& Skill, int32 Rank);

	// Skills that move the hero: AshenFeats.cpp
	/** Under way through the air or along the ground, driven there step by step. */
	struct FFlight
	{
		FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
		/** Seconds gone; negative when nowhere is being gone to. High is nothing along the ground. */
		float Time = -1.f, Takes = 0.5f, High = 0.f;
		EAshenGait Gait = EAshenGait::None;
		FRotator Face = FRotator::ZeroRotator;
		TFunction<void()> Land, Along;
		/** It has left the ground: only then can it land. */
		bool bUp = false;
	};
	FFlight Flight;
	/** Seconds of whirling left. */
	float Spinning = 0.f;
	/** A slam has come down and is to be let loose now. */
	bool bFeatDone = false;
	/** Which cut a skill's flourish is made with. */
	int32 FlourishStep = 0;
	static EAshenGait GaitOf(const FAshenTreeRow& Skill);
	bool Feat(const FName Id, const FAshenTreeRow& Skill, int32 Rank, const FAshenLook& Own, const FRotator& Aim, float Damage);
	void Fly(const FVector& To, float High, float Takes, EAshenGait Gait, TFunction<void()> Land, TFunction<void()> Along = nullptr);
	void FlightTick(float DeltaTime);
	/** Gone from here and there in a breath. */
	void Vanish(const FVector& To, const FRotator& Face, const FAshenLook& Own);
	void Appear(ACharacter* Foe, const FAshenLook& Own, float Round);

public:
	/** The blow being dealt is a spell's and not a weapon's. */
	bool bMagicNow = false;
	bool IsReady() const { return bReady; }
	int32 HeroLevel() const;
	/** An ordinary swing as the hero is now, chance of a double included. */
	float PlainBlow() const;
	/** The swing, and the health, of somebody who belongs on a floor of this level: no more than the hero's own unless Whole. */
	float FloorBlow(int32 Level, bool bWhole = false) const;
	float FloorHealth(int32 Level) const;
private:
	/** The War Table seen from above. */
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> TableEye;
	bool bKeepTable = false;
	void OpenWarMap();
	void LeaveTable();
	struct FAshenTread* Tread = nullptr;
	/** One blow of a skill on one enemy, with everything the skill adds to it. */
	void Strike(ACharacter* Enemy, float Amount, const FAshenTreeRow& Skill);
	void Heal(float Amount);
	/** Where an aimed skill lands: the enemy the camera looks at, or a little way ahead. */
	FVector AimPoint(float Reach) const;
	void Burst(const FVector& At, const FString& Element) const;
	void Burst(const FVector& At, const struct FAshenLook& Look) const;
	void Flash(const FVector& Centre, float Radius, const struct FAshenLook& Look) const;
	void Flash(const FVector& Centre, float Radius, const FString& Element) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WeaponPieces;

	UPROPERTY(Transient)
	TObjectPtr<class AAshenAura> Barrier;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ShieldPieces;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> Playing;

	/** Where the keys were added; by EndPlay a dead hero has no controller to ask. */
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> KeysAddedTo;

	void LoadTables();
	void ToggleGear() { OpenBook(1); }
	void OpenBook(int32 Chapter);
	void DrinkHealth() { DrinkPotion(false); }
	void DrinkMana() { DrinkPotion(true); }
	/** Damage after the worn gear's bonus and its chance of a double hit. */
	float WithGear(float Damage) const;

	/** The menu that is open, if any. */
	TSharedPtr<SWidget> Screen;
	UPROPERTY(Transient) TObjectPtr<class AAshenMirror> Mirror;
	static FString GaugeName(FName Path);
	/** Puts a menu over the game and pauses it. */
	void ShowScreen(TSharedRef<SWidget> Widget);

	/** The opening menus: title, vault, shaping a hero, choosing a calling. */
	void OpenDoor(int32 Door);
	void ShowFigure(int32 Door, const FAshenPerson& Person, FName Calling);
	/** Puts the hero back in the town, as they were or as somebody new. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void LeaveStage(bool bBegin);
	UPROPERTY(Transient) TObjectPtr<class AAshenStage> Stage;
	TSharedPtr<class SAshenTitle> Opening;
	TSharedPtr<class SAshenCard> Card;
	bool bBare = false;
	/** Seconds until the gate takes the hero down, and to which floor. */
	float Descending = -1.f;
	/** Seconds until the heroes' page opens after saving at the crystal. */
	float Saving = -1.f;
	/** Seconds until a door is through, and the shop beyond it: none for the street. */
	float Crossing = -1.f;
	FName CrossTo;
	UPROPERTY(Transient) TObjectPtr<class AAshenShop> Inside;
	void Cross();
	int32 DescendTo = 1;
	/** The raid the gate leads to, when it is not the dungeon. */
	FName RaidTo;
	int32 RaidTier = 0;
	class AAshenRaid* Raid() const;
	UPROPERTY(Transient) mutable TWeakObjectPtr<class AAshenRaid> RaidSeen;
	mutable double RaidLooked = -10.0;
	UPROPERTY() TObjectPtr<AAshenPet> Pet;
	UPROPERTY() TObjectPtr<UAshenHeroBody> HeroBody;
	/** Sends for, or sends away, the hero's companion. */
	void RefreshPet();
	float WalkSpeed = 0.f;
	bool bDied = false;
	const FAshenWeaponRow& Held() const { return Weapons[Weapon]; }

	/** Copies of the game's Data Tables, read when play begins. */
	TArray<FName> WeaponNames;
	TArray<FAshenWeaponRow> Weapons;
	FAshenCombatantRow HeroStats;

	/** How the weapon in hand is held, and how far its model sits turned in the grip. */
	EAshenHold Hold = EAshenHold::OneHand;
	FQuat HoldTilt = FQuat::Identity;
	/** Seconds into drinking a potion, or into the flourish a skill is cast with; negative when neither. */
	float Drinking = -1.f;
	float Flourish = -1.f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Flask;
	int32 SwingStep = INDEX_NONE;
	/** The blow this one came out of, if it is one of a chain. */
	int32 SwingAfter = INDEX_NONE;
	float SwingTime = 0.f;
	bool bStruck = false;
	bool bNextQueued = false;
	bool bShieldEquipped = false;
	int32 Weapon = 0;
	bool bBlocking = false;
	bool bReady = false;
	float Shield = 0.f;
	float ShieldTime = 0.f;
	/** Walking speed from gear, blocking and wounds together. */
	void UpdateSpeed();
	float GearSpeed = 0.f;
};
