#pragma once

#include "CoreMinimal.h"
#include "AshenFloorLayout.h"
#include "AshenRaid.h"
#include "GameFramework/Actor.h"
#include "AshenFloor.generated.h"

class ACharacter;
struct FAshenWild;
struct FAshenZone;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * Builds a whole dungeon floor from a seed and runs it: monsters wake as the player approaches, the boss guards
 * the stairs, and walking down the stairs loads the next floor. Keep the actor at the world origin.
 */
UCLASS()
class ASHENDUNGEON_API AAshenFloor : public AActor
{
	GENERATED_BODY()

public:
	AAshenFloor();

	UPROPERTY(EditAnywhere, Category = "Floor")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, Category = "Floor")
	float CellSize = 150.f;

	UPROPERTY(EditAnywhere, Category = "Floor")
	float WallHeight = 860.f;

	UPROPERTY(EditAnywhere, Category = "Floor")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, Category = "Floor")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, Category = "Floor")
	TObjectPtr<UMaterialInterface> PitMaterial;

	UPROPERTY(EditAnywhere, Category = "Floor")
	TObjectPtr<UMaterialInterface> DangerMaterial;

	UPROPERTY(EditAnywhere, Category = "Floor")
	float TorchIntensity = 60.f;

	UPROPERTY(EditAnywhere, Category = "Monsters")
	TSubclassOf<ACharacter> MonsterClass;

	UPROPERTY(EditAnywhere, Category = "Monsters")
	TSubclassOf<ACharacter> BossClass;

	UPROPERTY(VisibleInstanceOnly, Transient, BlueprintReadOnly, Category = "Floor")
	int32 FloorNumber = 1;

	/** World position of the floor surface at the centre of a cell. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	FVector CellLocation(int32 X, int32 Y) const;

	UFUNCTION(BlueprintPure, Category = "Floor")
	FVector GetStartLocation() const;

	UFUNCTION(BlueprintPure, Category = "Floor")
	FVector GetStairsLocation() const;

	UFUNCTION(BlueprintPure, Category = "Floor")
	FVector GetRoomLocation(int32 Room) const;

	/** How high the ground lies under a place: rooms stand at two heights. */
	double GroundAt(const FVector& At) const;
	/** Where the stairways are: the middle of each cell of stair. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	TArray<FVector> StairPlaces() const;
	/** The foot and the far end of every gallery. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	TArray<FVector> GalleryPlaces() const;

	UFUNCTION(BlueprintPure, Category = "Floor")
	bool AreStairsOpen() const { return bStairsOpen; }

	UFUNCTION(BlueprintPure, Category = "Floor")
	ACharacter* GetBoss() const { return Boss; }

	/** Puts one monster of a race on the floor, to look at or try things on. */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	ACharacter* AddMonster(FName Race, const FVector& At);

	/** For testing: puts a named one in a room at once. */
	UFUNCTION(BlueprintCallable, Category = "Floor")
	ACharacter* AddNamed(int32 Room);

	/** What F would do for somebody standing here; empty for nothing. */
	FString Prompt(const FVector& At) const;
	/** Does it. True when it takes a while, and Gathered then says how far along it is. */
	bool Use(const FVector& At);
	float Gathered(float Seconds) const;
	/** What is being worked at: 0 ore, 1 timber, 2 herbs, more for chests and the lost; none when nothing is. */
	int32 WorkKind(FString& Name, FName& Gives, int32& Rank) const;
	/** Until the water is looked over for where fish feed. */
	float UntilWater = 0.f;
	/** The end of the work: what came of it. */
	FString Reap();
	/** The cells about a place that have been seen, for the map. */
	TSharedPtr<struct FAshenChart> Chart() const;
	FString Title() const;
	/** What the screen shows of whoever rules here. */
	FAshenBossView BossView() const;
	/** The kind of place this floor is, whether hall or open country. */
	FAshenZone ZoneHere() const;
	bool IsWild() const { return Wilds != nullptr; }

	// ---- A.D's rhythm: four floors and a town, five floors and a town, a Guardian and a town
	/** Every tenth floor belongs to its Guardian. The others open once most of what lives there is dead. */
	static bool IsGuardians(int32 Floor) { return Floor % 10 == 0; }
	/** Whether the gate at a floor's end leads to town before the next floor. */
	static bool TownAfter(int32 Floor) { return Floor % 10 == 4 || Floor % 10 == 9 || Floor % 10 == 0; }
	/** How many more must fall before the gate opens; nought when it is open or a Guardian holds it. */
	UFUNCTION(BlueprintPure, Category = "Floor")
	int32 FoesLeft() const;
	/** What the chart says of the gate. */
	FString GateWords() const;

	UFUNCTION(BlueprintPure, Category = "Floor")
	TArray<FVector> NodePlaces() const;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Something to be found on the floor. */
	struct FNode
	{
		/** 0 ore, 1 timber, 2 flower, 3 somebody lost, 4 a chest. */
		int32 Kind = 0;
		FVector At = FVector::ZeroVector;
		FName Gives;
		int32 Rank = 1;
		FString Name;
		bool bTaken = false;
		TWeakObjectPtr<AActor> Who;
		TWeakObjectPtr<UStaticMeshComponent> Seen;
		/** A chest: its lid, how far it has swung, and how fine it is: 0 wood, 1 iron-bound, 2 gilded. */
		TWeakObjectPtr<UStaticMeshComponent> Lid;
		float Open = 0.f;
		int32 Fine = 0;
	};
	TArray<FNode> Nodes;
	/** The boughs of the forest halls, each kind drawn together. */
	UPROPERTY(Transient) TMap<FName, TObjectPtr<class UInstancedStaticMeshComponent>> Limbs;
	int32 Working = INDEX_NONE;
	void PlaceNodes();
	int32 NodeAt(const FVector& At) const;
	FString CannotWork(const FNode& Node) const;

	/** The two ends of a pair of rune circles. */
	TArray<FVector> Pads;
	float PadRest = 0.f;
	void PlacePads();
	/** The arch at the far end, its own for every kind of floor, and the swirl that fills it once the way is open. */
	void RaiseGates();
	/** The portal at the far end, shut until the floor is won. */
	UPROPERTY(Transient) TObjectPtr<class UAshenPortal> WayOut;
	UStaticMeshComponent* AddSwirl(const FVector& At, const FRotator& Turn, float Wide, float Seed, bool bShown);
	UStaticMeshComponent* AddModel(const TCHAR* Group, const TCHAR* Name, const FTransform& At, bool bSolid);

	/** How far a gallery is drawn out from its wall, against its height: two abreast must fit on it. */
	static constexpr float GalleryDeep = 1.9f;
	/** The stairways between the two heights, and the galleries along the walls: what one walks on, and what one sees. */
	void BuildClimbs();
	/** How high the ceiling is over a cell: higher over wider rooms, as in Ashen Descent. */
	float CeilingAt(int32 X, int32 Y) const;
	TArray<float> Heights;
	void Weather(float DeltaSeconds);

	// ---- the open country: which place this is, or none
	const FAshenWild* Wilds = nullptr;
	FString AskedPlace;
	/** How many cells each place lies from open ground, with a margin round the map. */
	TArray<uint8> Away_;
	/** How the open country rises and falls: a height at every half cell, in A.D's units, with the margin about it; and the ways as they were before the land was opened. */
	TArray<float> Hills_;
	/** How high the top of the mountain came out. */
	float Crown_ = 1.f;
	TArray<EAshenCell> Ways_;
	void ShapeHills(int32 LayoutSeed);
	double HillAt(int32 A, int32 B) const;
	double HillOver(double X, double Z) const;
public:
	/** What is underfoot on the mountain: grass at its foot, rock above, then snow, with ice where it is steep and high. */
	FName Footing(const FVector& Feet) const;
private:
	void WidenPaths();
	void FindReach();
	int32 ReachAt(int32 I, int32 J) const;
	/** How high the land stands, in A.D's units: at a corner of its lattice, and anywhere. */
	double LandAt(int32 A, int32 B, double* Away = nullptr) const;
	double LandOver(double X, double Z) const;
	void BuildWild(int32 LayoutSeed);
	void Grow(int32 LayoutSeed);
	void Raise();
	void WildWeather(float DeltaSeconds);
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Motes;
	TArray<FVector4> MotePlaces;
	TSet<int32> Seen_;
	/** A.D's hunt: at most one sleeping terror on a floor, which never bars the way down. */
	void LayHunt(int32 LayoutSeed);
	void MindHunt(float DeltaSeconds, ACharacter* Player);
	UPROPERTY() TObjectPtr<ACharacter> Hunted;
	int32 HuntRoom = INDEX_NONE;
	bool bHuntAwake = false, bHuntPaid = false;
	float HuntTold = 3.5f, HuntFar = 0.f, UntilSnore = 1.f;
	mutable TSharedPtr<struct FAshenChart> Drawn_;
	float UntilChart = 0.f;
	float UntilShade = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Torches;

	void Build(int32 LayoutSeed);
	void AddBlock(UInstancedStaticMeshComponent* Mesh, const FVector& Min, const FVector& Max);
	/** Lays the game's stone kit over the blocks and scatters its clutter along the walls. */
	void Decorate(int32 LayoutSeed);
	void AddTorch(const FVector& Location);
	void PlacePlayer(APawn* Player);
	ACharacter* SpawnMonster(TSubclassOf<ACharacter> Class, const FVector& Floor, float Scale);
	void WakeRooms(const FVector& PlayerLocation);
	void SpawnBoss(int32 InRoom);
	/** What waits in each room, settled when the floor is made so that it can be counted. */
	struct FPack { FName Race; int32 Count = 0; bool bLed = false; FIntPoint Off = FIntPoint::ZeroValue; };
	TMap<int32, TArray<FPack>> Packs;
	int32 PackTotal = 0, PackSlain = 0;
	/** The room where a named one lurks, or none. */
	int32 UniqueRoom = INDEX_NONE;
	bool bAmbushed = false;
	void PlanPacks();
	void SpawnPack(int32 Room, const FPack& Pack);
	void OpenStairs();
	void OnBossPhaseChanged(int32 Phase);
	void Say(const FString& Message) const;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Floors;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Walls;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Pillars;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> PitBottoms;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Stairs;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Roofs;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Pools;

	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UInstancedStaticMeshComponent> Kerbs;

	/** Sealed the old stairwell; the gate's swirl has taken its place. */
	UPROPERTY(VisibleAnywhere, Category = "Floor")
	TObjectPtr<UStaticMeshComponent> Gate;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Boss;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACharacter>> Monsters;

	FAshenFloorLayout Layout;
	TSet<int32> WokenRooms;
	bool bBossSpawned = false;
	bool bStairsOpen = false;
	bool bDescending = false;
	TSet<TWeakObjectPtr<ACharacter>> Rewarded;
	/** Which floor's line-up of races this floor uses. */
	FName Lineup() const;
	/** Makes a spawned enemy a particular race and role. */
	void Become(ACharacter* Monster, FName Race, FName Role, bool bLeads = false);
	void CallMinions(int32 Count);
	/** The row of DT_Bosses that rules this floor. */
	FName BossName;
	bool bPlayerPlaced = false;
	TWeakObjectPtr<APawn> LastPlayer;
};
