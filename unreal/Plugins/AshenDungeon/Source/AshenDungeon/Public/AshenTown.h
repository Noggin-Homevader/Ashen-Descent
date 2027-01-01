#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AshenTown.generated.h"

/**
 * The town the descent starts from. It builds its own ground, walls and four places to visit:
 * the merchant, the stash, the dungeon gate and the campfire where heroes are changed.
 */
UCLASS()
class ASHENDUNGEON_API AAshenTown : public AActor
{
	GENERATED_BODY()

public:
	AAshenTown();

	UPROPERTY(EditAnywhere, Category = "Town")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, Category = "Town")
	TObjectPtr<UMaterialInterface> WallMaterial;

	/** Set to 0-5 to look at a town your hero has not reached; -1 follows the hero. */
	UPROPERTY(EditAnywhere, Category = "Town")
	int32 PreviewTown = -1;

	/** The place within reach of a point: 0 merchant, 1 stash, 2 gate, 3 campfire, 4 kennel, or -1. */
	UFUNCTION(BlueprintPure, Category = "Town")
	int32 StationAt(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "Town")
	FVector GetStationLocation(int32 Station) const;

	/** Whether somebody stands by the War Table. */
	bool AtWarTable(const FVector& Location) const;
	UFUNCTION(BlueprintPure, Category = "Town")
	FVector GetWarTable() const { return WarTable; }

	/** Something that stands on the War Table: a raid's beast, or a town by T and its number. */
	struct FBoardPiece
	{
		FName Key;
		FVector At;
		class UStaticMeshComponent* Beast = nullptr;
		FVector Rest = FVector::ZeroVector;
		float Size = 1.f;
		float Up = 0.f;
	};
	const TArray<FBoardPiece>& GetBoard() const { return Board; }
	/** The way that is right on the board, for one reading it. */
	FVector BoardRight() const;
	/** Where a place in the world is on the board: right and up from its middle. */
	FVector2D OnBoard(const FVector& At) const;
	/** Sets a camera over a place on the board, this high above it. */
	void PlaceEye(AActor* Eye, const FVector2D& Over, float High) const;
	/** Raises the piece that is pointed at a little, and sets the others down. */
	void LiftPiece(FName Key, float DeltaSeconds);
	void ShowLettering(bool bShown);
	/** What the ground is made of at a place: stone, wood, grass, dirt, snow or sand. */
	FName Footing(const FVector& At) const;

	static FString StationName(int32 Station);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** The shop whose door is within reach, or none. */
	FName DoorAt(const FVector& Location) const;
	/** On the street before a shop's door, looking away from it. */
	FTransform Doorstep(FName Shop, float HalfHeight) const;
	/** Puts the town away while the hero is in one of its rooms, or brings it back. */
	void SetIndoors(bool bIndoors);

	/** Where the hero stands on coming into the town, and which way they look. */
	FTransform Arrival(float HalfHeight) const;
	/** A.D has six towns, a new one every twenty floors, and then they come round again. */
	static constexpr int32 Towns = 6;
	/** What a town is called, and the words under its name. */
	static FString NameOf(int32 Town, FString* Under = nullptr);
	/** Seen from straight above, with its doors named. */
	TSharedPtr<struct FAshenChart> Chart();
	/** Which of the six stands now. */
	static int32 Standing();
	/** The save crystal in its gazebo. */
	class UAshenShrine* GetShrine() const { return Shrine; }
	class UAshenFountain* GetFountain() const { return IsHidden() ? nullptr : Fountain.Get(); }

private:
	/** Puts up the town: the game's own streets, houses, trees and lamps. */
	void Build(int32 Town);
	/** Its people, who are only there while the game runs. */
	void Populate();
	class UStaticMeshComponent* Model(const TCHAR* Name, bool bSolid);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Made;
	UPROPERTY(Transient) TObjectPtr<class UAshenShrine> Shrine;
	UPROPERTY(Transient) TObjectPtr<class AAshenCourt> Court;
	/** Snow, embers, spores, spray or star-dust, by the town. */
	UPROPERTY(Transient) TObjectPtr<class UInstancedStaticMeshComponent> Motes;
	TArray<FVector4> MotePlaces;
	/** The town's paint without its moss. */
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Bare;
	void Weather(float DeltaSeconds);

	/** Things that turn: the healing fountain's orb. */
	UPROPERTY(Transient)
	TObjectPtr<class UAshenFountain> Fountain;

	/** The street lamps: the nearest few throw shadows. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> Lamps;
	float UntilShade = 0.f;
	/** What lights the sky, put out indoors. */
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Heaven;

	void SetWarTable();
	/** The crystal's square, and the signposts at the crossings. */
	void Ways();
	FVector WarTable = FVector::ZeroVector;
	TArray<FBoardPiece> Board;
	/** The names painted on the board, put away while it is read from above. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UTextRenderComponent>> Lettering;
	bool bTableSet = false;

	TSharedPtr<struct FAshenChart> Drawn_;
	int32 Built = INDEX_NONE;
	bool bPlayerPlaced = false;
	bool bPeopled = false;
};
