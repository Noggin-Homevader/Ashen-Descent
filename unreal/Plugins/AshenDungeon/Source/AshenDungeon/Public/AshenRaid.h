#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenRaid.generated.h"

namespace AshenFlow { struct FLayer; }

struct FAshenLook;
class ACharacter;
class UAshenRaidBody;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** One of Ashen Descent's four raids, as its War Table tells of it. */
struct FAshenRaidDef
{
	const TCHAR* Key;
	const TCHAR* Name;
	const TCHAR* Title;
	const TCHAR* Where;
	const TCHAR* Element;
	const TCHAR* Colour;
	/** The mark each victory gives. */
	const TCHAR* Mark;
	const TCHAR* Scouted;
	const TCHAR* Falls;
	const TCHAR* Says;
	const TCHAR* Tale;
	/** The floor that opens it. */
	int32 Home;
	/** Its moves: the first two open the fight and each phase adds the next. */
	TArray<const TCHAR*> Moves;
	TArray<TPair<const TCHAR*, const TCHAR*>> Expect;
	float Scale;

	static const TArray<FAshenRaidDef>& All();
	static const FAshenRaidDef* Of(FName Key);
};

/** How far a raid's field runs from its middle, each way: the great winged one has twice the ground of the rest. */
struct FAshenRaidField
{
	static float X, Y;
};

/** What holds over the whole field for as long as the fight lasts. */
enum class EAshenLaw : uint8 { None, Embers, Strikes, Dark, Miasma, Undertow, Gale, Cold, Barrow };

/** One of the three faces of a raid: harder each time, and another fight each time. */
struct FAshenRaidTier
{
	const TCHAR* Key;
	int32 Tier;
	const TCHAR* Title;
	const TCHAR* Element;
	const TCHAR* Colour;
	FLinearColor Dye;
	EAshenLaw Law;
	const TCHAR* LawName;
	const TCHAR* LawTip;
	/** None for the first, which keeps the raid's own. */
	TArray<const TCHAR*> Moves;
	const TCHAR* Tale;
	TArray<TPair<const TCHAR*, const TCHAR*>> Expect;

	static const TArray<FAshenRaidTier>& All();
	static const FAshenRaidTier& Of(FName Key, int32 Tier);
	static const TCHAR* Rank(int32 Tier);
};

/** What the screen shows of a raid boss. */
struct FAshenBossView
{
	bool bOn = false;
	FString Name;
	FLinearColor Colour = FLinearColor::White;
	float Health = 0.f, Stagger = 0.f;
	int32 Phase = 1, Phases = 5;
	bool bDown = false, bBerserk = false, bAnswer = false;
	FString Cast, Tip;
	float CastShare = 0.f;
	/** How much of a chant is broken, or below nothing when there is none. */
	float Broken = -1.f;
	/** What the field itself is doing to the hero, from nothing to too much; below nothing when it does not. */
	float Burden = -1.f;
	FString BurdenName;
	/** Whether it can be staggered down. */
	bool bReels = true;
};

/**
 * A raid: an open-air field of its own, one enormous thing to fight on it, and every one of its mechanics.
 * Lengths inside are in Ashen Descent's own units about the middle of the field.
 */
UCLASS()
class ASHENDUNGEON_API AAshenRaid : public AActor
{
	GENERATED_BODY()

public:
	AAshenRaid();

	/** The raid being fought in this world, if any. */
	static AAshenRaid* In(const UObject* World);

	/** Puts it all up. Scouting is an easier fight for ordinary spoils. */
	void Begin(FName Raid, int32 InTier, int32 Floor, TSubclassOf<ACharacter> Monsters, TSubclassOf<ACharacter> BossBody);

	virtual void Tick(float DeltaSeconds) override;

	FString Prompt(const FVector& At) const;
	void Use(const FVector& At);
	FString Title() const;
	TSharedPtr<struct FAshenChart> Chart() const;
	mutable TSharedPtr<struct FAshenChart> Drawn_;
	FAshenBossView View() const;
	bool IsFighting() const;
	FName GetKey() const;

	/** For testing: starts one of its moves at once. */
	UFUNCTION(BlueprintCallable, Category = "Raid") bool TryMove(FName Move);
	UFUNCTION(BlueprintPure, Category = "Raid") ACharacter* GetBoss() const { return Boss; }
	UFUNCTION(BlueprintPure, Category = "Raid") FString Describe() const;
	/** For testing: where the next answer is, or the hero's own place when there is none. */
	UFUNCTION(BlueprintPure, Category = "Raid") FVector SafePlace() const;
	UFUNCTION(BlueprintPure, Category = "Raid") FVector Centre() const { return Middle; }

private:
	struct FZone { FVector2D At; float Left, Total, Radius, Hurt; FName Move; };
	struct FSafe { FVector2D At; float Radius; };
	/** Those called for a good while from now outlast a fall. */
	struct FLater { float In; TFunction<void()> Do; bool bLong; };
	struct FProp { TWeakObjectPtr<UStaticMeshComponent> Mesh; FVector2D At; int32 Kind; float Seed; };
	struct FYoung { TWeakObjectPtr<ACharacter> Who; int32 Kind; bool bBurst = false; };

	void BuildGround();
	void BuildSky();
	void BuildArena();
	void Weather(float DeltaSeconds);
	UStaticMeshComponent* Put(const TCHAR* Model, const FVector2D& At, float Size, float Yaw, float Tilt, float High);
	float GroundAt(double X, double Y) const;

	FVector World(const FVector2D& At, float High = 0.f) const;
	FVector2D Local(const FVector& At) const;
	FVector2D HeroAt() const;
	FVector2D HeroGoing() const;
	/** The nearest place that far inside the edge. */
	static FVector2D Within(FVector2D At, float Margin);

	void RaiseBoss();
	void Fight(float DeltaSeconds);
	void PoseBoss(float DeltaSeconds);
	float StartMove(FName Move);
	void EndMove(FName Move);
	void Zone(const FVector2D& At, float After, float Radius, float Hurt);
	void Later(float In, TFunction<void()> Do) { Coming.Add({ In, MoveTemp(Do), In > 15.f }); }
	bool Able() const;
	/** A blow worth a share of the hero's own health, whatever they wear. */
	void Share(float Part);
	void Boom(const FVector2D& At, float Radius);
	void Stagger(float Amount);
	void Fall(float Seconds, const FString& Words);
	void Clear();
	void CallYoung(int32 Kind, int32 Count, float Away);
	int32 Living(int32 Kind) const;
	void Tell(const FString& Message, float Seconds = 3.5f) const;
	void Won();
	void Lost();
	bool Sheltered(const FSafe& Stone) const;
	float Buried() const;
	void DrawZones();

	// What the attacks look like: AshenRaidShow.cpp
	/** How a thing comes and goes: out of the ground, torn along it, out of the sky, rolling over it, as a wave, or up to stay. */
	enum class EWay : uint8 { Erupt, Tear, Drop, Roll, Surge, Stand };
	struct FThing { TWeakObjectPtr<UStaticMeshComponent> Mesh; EWay Way; FVector2D From, To; float Age, Takes, Holds, Scale, Yaw, Seed; };
	TArray<FThing> Things;
	/** Ground marked since the last look, still to be given what will land on it. */
	TArray<FZone> Fresh;
	float DoomFor = 0.f, DoorSeen = 0.f;
	double LastBand = 1.0e6;
	UStaticMeshComponent* Thing(const TCHAR* Name, float Scale);
	void Raise(const TCHAR* Name, EWay Way, const FVector2D& From, const FVector2D& To, float Wait, float Takes, float Holds, float Scale, float Yaw);
	void Spend(const AshenFlow::FLayer& Layer, const FVector& Where);
	void Burst(const FVector2D& Place, float Radius, float Force);
	void Rend(const FVector2D& From, double Way, float Wait);
	void Beam(const FVector& From, const FVector& To, float Wide, float Lasts);
	void Lash(const FVector& From, const FVector& To);
	void Dress();
	void Open(FName Move);
	void Close(FName Move);
	void Slam(double Spared);
	void MoveThings(float DeltaSeconds);
	void ClearThings();
	int32 Moveset() const;
	const TArray<const TCHAR*>& Moves() const;
	FAshenLook Hue() const;
	/** The law of the field, moment by moment. */
	void Rule(float DeltaSeconds);
	void Lights(int32 Count, float Radius, float Fuel);
	/** How far along its blow it is, for whatever it is casting. */
	void Beat(struct FAshenRaidPose& Pose) const;
	void Echo(float Seconds);
	bool InTheAir() const;
	/** The ground shakes underfoot, more the nearer it is. */
	void Quake(const FVector& Where, float Hard) const;

	int32 Tier = 1;
	/** How long it waits between its moves, against the measured pace. */
	float Haste = 1.f;
	const FAshenRaidTier* Face = nullptr;
	struct FPool { FVector2D At; float Radius, Left, Hurt; };
	TArray<FPool> Pools;
	struct FWell { FVector2D At, Way; float Radius, Fuel, Back; };
	TArray<FWell> Wells;
	struct FSeed { FVector2D At; bool bOut; };
	TArray<FSeed> Seeds;
	float Burden = 0.f, UntilLaw = 6.f, UntilBite = 0.f, WindWay = 0.f, WindFor = 0.f, UntilSparks = 0.f;
	float BeamAt = 0.f, BeamWay = 1.f, Door = 0.f;
	int32 Blows = 0;
	/** On the wing: before it is nothing, then where each pass runs. */
	float Aloft = 0.f;
	/** Shades that strike with it. */
	UPROPERTY(Transient) TArray<TObjectPtr<UAshenRaidBody>> Shades;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> ShadeFrames;
	TArray<FVector2D> ShadeAt;
	float ShadesFor = 0.f;
	float FacingPace = 0.f, Pace = 0.f;

	const FAshenRaidDef* Def = nullptr;
	bool bScouting = true;
	int32 FloorNumber = 10;
	FVector Middle = FVector::ZeroVector;
	UPROPERTY() TSubclassOf<ACharacter> MonsterClass;
	UPROPERTY() TSubclassOf<ACharacter> BossClass;

	UPROPERTY(Transient) TObjectPtr<ACharacter> Boss;
	UPROPERTY(Transient) TObjectPtr<UAshenRaidBody> Body;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Frame;
	UPROPERTY(Transient) TObjectPtr<class UAshenField> Danger;
	UPROPERTY(Transient) TObjectPtr<class UAshenField> Haven;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Motes;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkyPaint;
	UPROPERTY(Transient) TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY(Transient) TObjectPtr<class USkyLightComponent> Air;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Heart;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> Fill;
	bool bLit = false;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WayHome;
	TArray<FVector4> MotePlaces;

	TArray<FZone> Zones;
	TArray<FSafe> Safe;
	TArray<FLater> Coming;
	TArray<FProp> Falling;
	TArray<FYoung> Young;

	FVector2D At = FVector2D::ZeroVector;
	float Facing = 180.f;
	bool bPlaced = false, bAwake = false, bOver = false, bLost = false, bBerserk = false;
	float FightFor = 0.f, Waited = 0.f, OverFor = 0.f;
	int32 Phase = 0, NextMove = 0;
	float Gap = 3.2f, Turning = 0.f, Down = 0.f, Reeling = 0.f, Power = 1.f;
	FName Casting;
	float CastFor = 0.f, CastTime = 1.f;
	TMap<FName, float> LastUsed;
	double SeenHP = 0.0, ChantHP = 0.0;
	float ChantStuns = 0.f, Broken = 0.f;
	float Pull = 0.f, Push = 0.f;
	float Swing = -1.f, UntilSwing = 2.f;
	bool bSwung = false;
	/** A dash: before it is nothing, then from one place to another. */
	float DashFor = -1.f, DashTime = 1.f;
	FVector2D DashFrom, DashTo;
	/** Going round through the air to where the next pass begins: from where, by way of where, and how far through. */
	float WheelFor = -1.f, WheelTime = 1.f, Stoop = 0.f, LastFacing = 0.f;
	FVector2D WheelFrom, WheelBy;
	/** How high it is now, over the field. */
	float Height() const;
	float SnapFor = 0.f;
	float BreathAt = 0.f, BreathWay = 1.f, UntilPuff = 0.f, UntilSign = 0.f;
	float Dim = 0.f;
	float Stage[6] = {};
};
