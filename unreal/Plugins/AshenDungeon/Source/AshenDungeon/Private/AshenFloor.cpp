#include "AshenFloor.h"
#include "AshenSparks.h"
#include "AshenMeter.h"
#include "AshenKin.h"

#include "AshenGrade.h"
#include "AshenGuardian.h"
#include "AshenDyes.h"
#include "AshenMonsterBody.h"
#include "AshenVillager.h"
#include "AshenRanks.h"
#include "AshenVoice.h"
#include "AshenRelics.h"
#include "AshenWild.h"
#include "AshenZone.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/TextureCube.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AshenKitComponent.h"
#include "AshenRaid.h"
#include "AshenModels.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#include "AshenBossComponent.h"
#include "AshenCombat.h"
#include "AshenCourt.h"
#include "AshenData.h"
#include "AshenMonster.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AshenSave.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float PitDepth = 600.f;
	constexpr float FallLimit = -350.f;
	constexpr int32 StairSteps = 5;
	constexpr float StepDrop = 35.f;

	FAshenCombatantRow Combatant(const TCHAR* Name)
	{
		return AshenData::Row<FAshenCombatantRow>(TEXT("DT_GameCombatants"), Name);
	}

	FName PickRole(int32 Floor)
	{
		const float Roll = FMath::FRand();
		if (Roll < 0.4f) return TEXT("grunt");
		if (Roll < 0.55f) return TEXT("brute");
		if (Roll < 0.75f) return TEXT("archer");
		if (Roll < 0.9f || Floor < 2) return TEXT("mage");
		return TEXT("cleric");
	}

	float Deeper(int32 Floor)
	{
		return 1.f + 0.12f * (Floor - 1);
	}

	void SetHealth(ACharacter* Monster, float Health)
	{
		AshenCombat::SetNumber(Monster, TEXT("Max HP"), Health);
		AshenCombat::SetNumber(Monster, TEXT("Current HP"), Health);
	}
}

AAshenFloor::AAshenFloor()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Movable, so that floors after the first can be rebuilt during play.
	auto MakeBlocks = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Mesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Cube.Object);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		return Mesh;
	};
	Floors = MakeBlocks(TEXT("Floors"));
	Walls = MakeBlocks(TEXT("Walls"));
	Pillars = MakeBlocks(TEXT("Pillars"));
	PitBottoms = MakeBlocks(TEXT("PitBottoms"));
	Stairs = MakeBlocks(TEXT("Stairs"));

	// Roofs stop the camera and nothing else, and let the light of the floor alone.
	Roofs = MakeBlocks(TEXT("Roofs"));
	Roofs->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Roofs->SetCollisionObjectType(ECC_WorldDynamic);
	Roofs->SetCollisionResponseToAllChannels(ECR_Ignore);
	Roofs->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Roofs->SetCastShadow(false);
	Roofs->SetCanEverAffectNavigation(false);
	Roofs->bAffectDynamicIndirectLighting = false;
	Roofs->bAffectDistanceFieldLighting = false;
	Pools = MakeBlocks(TEXT("Pools"));
	Pools->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pools->SetCastShadow(false);
	Pools->SetCanEverAffectNavigation(false);
	// Nobody walks on water: an unseen kerb round it, which shots and the camera pass over.
	Kerbs = MakeBlocks(TEXT("Kerbs"));
	Kerbs->SetVisibility(false);
	Kerbs->SetCollisionObjectType(ECC_Vehicle);
	Kerbs->SetCollisionResponseToAllChannels(ECR_Ignore);
	Kerbs->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	Gate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gate"));
	Gate->SetupAttachment(RootComponent);
	Gate->SetStaticMesh(Cube.Object);
	Gate->SetMobility(EComponentMobility::Movable);
	Gate->SetCollisionProfileName(TEXT("BlockAll"));
}

FVector AAshenFloor::CellLocation(int32 X, int32 Y) const
{
	// The floor runs along world +X, from the entrance to the stairs.
	return FVector((Y + 0.5f) * CellSize, (X + 0.5f - FAshenFloorLayout::SizeX / 2) * CellSize, Wilds ? HillOver((X + 0.5) * 40.0, (Y + 0.5) * 40.0) * CellSize / 40.0 : Layout.HeightAt(X, Y) * CellSize);
}

double AAshenFloor::GroundAt(const FVector& At) const
{
	if (Wilds)
	{
		return LandOver((At.Y / CellSize + FAshenFloorLayout::SizeX / 2) * 40.0, At.X / CellSize * 40.0) * CellSize / 40.0;
	}
	return CellLocation(FMath::FloorToInt(At.Y / CellSize + FAshenFloorLayout::SizeX / 2), FMath::FloorToInt(At.X / CellSize)).Z;
}

TArray<FVector> AAshenFloor::StairPlaces() const
{
	TArray<FVector> Out;
	for (int32 Index = 0; Index < FAshenFloorLayout::SizeX * FAshenFloorLayout::SizeY; ++Index)
	{
		if (const FIntPoint Cell(Index % FAshenFloorLayout::SizeX, Index / FAshenFloorLayout::SizeX); Layout.IsStep(Cell.X, Cell.Y))
		{
			Out.Add(CellLocation(Cell.X, Cell.Y));
		}
	}
	return Out;
}

TArray<FVector> AAshenFloor::GalleryPlaces() const
{
	TArray<FVector> Out;
	for (const FAshenGallery& Each : Layout.Galleries)
	{
		const FIntPoint Foot = Each.Cell(-1), End = Each.Cell(Each.Last);
		Out.Add(CellLocation(Foot.X, Foot.Y));
		Out.Add(CellLocation(End.X, End.Y) + FVector(0.f, 0.f, FAshenFloorLayout::GalleryRise * CellSize));
	}
	return Out;
}

FVector AAshenFloor::GetStartLocation() const
{
	return CellLocation(Layout.Start.X, Layout.Start.Y);
}

FVector AAshenFloor::GetStairsLocation() const
{
	return CellLocation(Layout.StairsMin.X + 1, Layout.StairsMin.Y + 1);
}

FVector AAshenFloor::GetRoomLocation(int32 Room) const
{
	return Layout.Rooms.IsValidIndex(Room)
		? CellLocation(Layout.Rooms[Room].CenterX(), Layout.Rooms[Room].CenterY())
		: FVector::ZeroVector;
}

void AAshenFloor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build(Seed);
}

void AAshenFloor::AddBlock(UInstancedStaticMeshComponent* Mesh, const FVector& Min, const FVector& Max)
{
	Mesh->AddInstance(FTransform(FQuat::Identity, (Min + Max) * 0.5f, (Max - Min) / 100.f), /*bWorldSpace*/ true);
}

void AAshenFloor::AddTorch(const FVector& Location)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Candelas;
	const FAshenZone Zone = ZoneHere();
	Light->Intensity = TorchIntensity * Zone.TorchPower * 1.5f;
	Light->AttenuationRadius = 1650.f;
	// Warm, but with enough blue left that cloth and steel keep their colours.
	// Its own colour, but half way to firelight, so that cloth and steel keep theirs.
	Light->LightColor = FMath::Lerp(FLinearColor(Zone.Torch), FLinearColor(1.f, 0.72f, 0.45f), 0.42f).ToFColor(true);
	Light->SourceRadius = 14.f;
	Light->CastShadows = false;
	Light->RegisterComponent();
	Light->SetWorldLocation(Location);
	Torches.Add(Light);
}

void AAshenFloor::Build(int32 LayoutSeed)
{
	Layout.Generate(LayoutSeed, IsGuardians(FloorNumber));
	Wilds = AskedPlace.IsEmpty() ? FAshenWild::Of(FloorNumber) : FAshenWild::Named(AskedPlace);
	if (Wilds)
	{
		Layout.Weather(LayoutSeed);
		Ways_ = Layout.Cells;
		const bool bPeak = Wilds->bPeak;
		Layout.Spread(LayoutSeed, bPeak ? 1.6f : Wilds->Lie == FAshenWild::ELie::Mire ? 3.2f : 6.f, bPeak ? 0.f : 0.78f);
	}
	else if (!IsGuardians(FloorNumber))
	{
		// Open country has its own hills, and a Guardian holds level ground.
		Layout.RaiseLevels(LayoutSeed);
	}

	if (!Wilds && !FindComponentByClass<UPostProcessComponent>())
	{
		AshenGrade::Add(this, AshenGrade::EMood::Dungeon);
	}
	TInlineComponentArray<UPointLightComponent*> OldLights(this);
	for (UPointLightComponent* Light : OldLights)
	{
		Light->DestroyComponent();
	}
	Torches.Reset();
	for (UInstancedStaticMeshComponent* Mesh : { Floors.Get(), Walls.Get(), Pillars.Get(), PitBottoms.Get(), Stairs.Get(), Roofs.Get(), Pools.Get(), Kerbs.Get() })
	{
		Mesh->ClearInstances();
	}
	if (Wilds)
	{
		BuildWild(LayoutSeed);
		Gate->SetVisibility(false);
		Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	const FAshenZone Zone = ZoneHere();
	if (Zone.Walls == FAshenZone::EWall::Stone)
	{
		Layout.PlanGalleries(LayoutSeed, IsGuardians(FloorNumber) ? 0.f : 0.6f);
	}
	auto Rock = [this](const FLinearColor& Colour, float Moss) -> UMaterialInterface*
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Packs/Dungeon/M_AshenStone.M_AshenStone"));
		UMaterialInstanceDynamic* Own = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
		if (Own)
		{
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour);
			Own->SetScalarParameterValue(TEXT("Moss"), Moss);
		}
		return Own ? static_cast<UMaterialInterface*>(Own) : WallMaterial.Get();
	};
	const float Moss = Zone.IsForest() ? 1.f : Zone.Weather == FAshenZone::EWeather::Embers || Zone.Weather == FAshenZone::EWeather::Snow ? 0.f : 0.15f;
	UMaterialInterface* Bare = Rock(Zone.Rock, Moss);
	Floors->SetMaterial(0, Rock(Zone.Ground, Moss));
	Stairs->SetMaterial(0, Rock(Zone.Ground, Moss));
	Walls->SetMaterial(0, Bare);
	Roofs->SetMaterial(0, Rock(Zone.Rock * 0.7f, 0.f));
	Pillars->SetMaterial(0, Bare);
	PitBottoms->SetMaterial(0, Rock(Zone.Rock * 0.35f, 0.f));
	if (UMaterialInterface* Liquid = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenLiquid.M_AshenLiquid")))
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Liquid, this);
		const bool bLava = Zone.Pools == FAshenZone::EPool::Lava;
		Own->SetVectorParameterValue(TEXT("ColA"), Zone.Deep);
		Own->SetVectorParameterValue(TEXT("ColB"), Zone.Light);
		Own->SetVectorParameterValue(TEXT("ColC"), Zone.Seam);
		Own->SetScalarParameterValue(TEXT("Vein"), bLava ? 0.9f : 0.3f);
		Own->SetScalarParameterValue(TEXT("Glow"), bLava ? 7.f : 0.12f);
		Own->SetScalarParameterValue(TEXT("Speed"), bLava ? 0.5f : 1.f);
		Own->SetScalarParameterValue(TEXT("Rough"), bLava ? 0.7f : 0.1f);
		Pools->SetMaterial(0, Own);
		// Water is its own thing, to be seen into; only what is molten keeps the old paint.
		if (UMaterialInterface* Clear = bLava ? nullptr : AshenWild::Water(this, Zone.IsForest() ? AshenWild::EWater::Tarn : AshenWild::EWater::Clear))
		{
			Pools->SetMaterial(0, Clear);
		}
	}
	// Ceilings sized to each space.
	Heights.Init(0.f, FAshenFloorLayout::SizeX * FAshenFloorLayout::SizeY);
	float Highest = 0.f;
	for (int32 Y = 0; Y < FAshenFloorLayout::SizeY; ++Y)
	{
		for (int32 X = 0; X < FAshenFloorLayout::SizeX; ++X)
		{
			float High = WallHeight * 0.72f;
			for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
			{
				const FAshenRoom& Room = Layout.Rooms[Index];
				if (X >= Room.X0 && Y >= Room.Y0 && X < Room.X0 + Room.Width && Y < Room.Y0 + Room.Length)
				{
					High = Index == Layout.Rooms.Num() - 1 ? WallHeight * 1.45f : WallHeight * (FMath::Min(Room.Width, Room.Length) >= 9 ? 1.f : 0.9f);
				}
			}
			// A room on the upper level is as tall as any other.
			High += (Layout.IsStep(X, Y) ? FAshenFloorLayout::Rise : Layout.HeightAt(X, Y)) * CellSize;
			Heights[Y * FAshenFloorLayout::SizeX + X] = High;
			Highest = FMath::Max(Highest, High);
		}
	}
	Gate->SetMaterial(0, DangerMaterial);

	const float Half = CellSize * 0.5f;
	for (int32 Y = 0; Y < FAshenFloorLayout::SizeY; ++Y)
	{
		for (int32 X = 0; X < FAshenFloorLayout::SizeX; ++X)
		{
			FVector Centre = CellLocation(X, Y);
			const FVector Plumb(Centre.X, Centre.Y, 0.0);
			Centre.Z = Layout.LowAt(X, Y) * CellSize;
			if (Layout.Get(X, Y) != EAshenCell::Wall)
			{
				// Solid from this ceiling up to the highest, so a low passage has a lintel over it.
				AddBlock(Roofs, Plumb + FVector(-Half, -Half, CeilingAt(X, Y)), Plumb + FVector(Half, Half, Highest + 60.f));
			}
			const FVector Low = Centre - FVector(Half, Half, 0.f);
			const FVector High = Centre + FVector(Half, Half, 0.f);
			const FVector Depth(0.f, 0.f, PitDepth);

			switch (Layout.Get(X, Y))
			{
			case EAshenCell::Floor:
				// Deep blocks, so their sides form the walls of the pits.
				AddBlock(Floors, Low - Depth, High);
				break;

			case EAshenCell::Pit:
				if (Zone.Pools != FAshenZone::EPool::Chasm)
				{
					AddBlock(PitBottoms, Low - FVector(0.f, 0.f, 220.f), High - FVector(0.f, 0.f, 170.f));
					AddBlock(Pools, Low - FVector(0.f, 0.f, 60.f), High - FVector(0.f, 0.f, 32.f));
					AddBlock(Kerbs, Low - FVector(-14.f, -14.f, 40.f), High + FVector(-14.f, -14.f, 260.f));
					break;
				}
				AddBlock(PitBottoms, Low - Depth - FVector(0.f, 0.f, 50.f), High - Depth);
				break;

			case EAshenCell::Pillar:
				AddBlock(Floors, Low - Depth, High);
				AddBlock(Pillars, Centre - FVector(55.f, 55.f, 0.f), Plumb + FVector(55.f, 55.f, CeilingAt(X, Y)));
				break;

			case EAshenCell::Stairs:
				// Where the gate stands.
				AddBlock(Floors, Low - Depth, High);
				break;

			case EAshenCell::Wall:
			{
				// Only walls that touch open space are built.
				bool bExposed = false;
				for (int32 DY = -1; DY <= 1 && !bExposed; ++DY)
				{
					for (int32 DX = -1; DX <= 1 && !bExposed; ++DX)
					{
						const EAshenCell Next = Layout.Get(X + DX, Y + DY);
						bExposed = Next != EAshenCell::Wall;
					}
				}
				if (bExposed)
				{
					AddBlock(Walls, Low - Depth, High + FVector(0.f, 0.f, Highest + 60.f));
				}
				break;
			}
			}
		}
	}

	BuildClimbs();
	Decorate(LayoutSeed);

	Gate->SetVisibility(false);
	Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UExponentialHeightFogComponent* Haze = FindComponentByClass<UExponentialHeightFogComponent>();
	if (!Haze)
	{
		Haze = NewObject<UExponentialHeightFogComponent>(this);
		Haze->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Haze->SetupAttachment(RootComponent);
		Haze->RegisterComponent();
	}
	Haze->SetFogDensity(Zone.FogThick);
	Haze->SetFogHeightFalloff(0.05f);
	Haze->SetStartDistance(700.f);
	Haze->SetFogMaxOpacity(0.85f);
	Haze->SetFogInscatteringColor(Zone.Fog);

	// What light the stone itself gives back, so nothing stands wholly black.
	USkyLightComponent* Air = FindComponentByClass<USkyLightComponent>();
	if (!Air)
	{
		Air = NewObject<USkyLightComponent>(this);
		Air->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Air->SetupAttachment(RootComponent);
		Air->SetMobility(EComponentMobility::Movable);
		Air->SourceType = SLS_SpecifiedCubemap;
		Air->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube"));
		Air->bLowerHemisphereIsBlack = false;
		Air->CastShadows = false;
		Air->RegisterComponent();
	}
	Air->SetIntensity(1.1f);
	Air->SetLightColor(FMath::Lerp(FLinearColor(Zone.Torch), FLinearColor(0.75f, 0.72f, 0.8f), 0.5f));
	for (TActorIterator<ASkyLight> Other(GetWorld()); Other; ++Other)
	{
		Other->GetLightComponent()->SetVisibility(false);
	}

	// A torch near two opposite corners of each room, and more in the boss room.
	for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
	{
		const FAshenRoom& Room = Layout.Rooms[Index];
		const FVector Height(0.f, 0.f, 300.f);
		{
			// A softer light high in the middle, that reaches round the pillars.
			UPointLightComponent* Middle = NewObject<UPointLightComponent>(this);
			Middle->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Middle->SetupAttachment(RootComponent);
			Middle->SetMobility(EComponentMobility::Movable);
			Middle->IntensityUnits = ELightUnits::Candelas;
			Middle->Intensity = TorchIntensity * (Index == Layout.Rooms.Num() - 1 ? 1.5f : 0.7f);
			Middle->AttenuationRadius = Index == Layout.Rooms.Num() - 1 ? 2300.f : 1700.f;
			Middle->LightColor = FMath::Lerp(FLinearColor(Zone.Torch), FLinearColor(0.9f, 0.85f, 0.85f), 0.45f).ToFColor(true);
			Middle->SourceRadius = 60.f;
			Middle->CastShadows = false;
			Middle->RegisterComponent();
			Middle->SetWorldLocation(CellLocation(Room.CenterX(), Room.CenterY()) + FVector(0.f, 0.f, 520.f));
		}
		AddTorch(CellLocation(Room.X0 + 1, Room.Y0 + 1) + Height);
		AddTorch(CellLocation(Room.X0 + Room.Width - 2, Room.Y0 + Room.Length - 2) + Height);
		if (Index == Layout.Rooms.Num() - 1)
		{
			AddTorch(CellLocation(Room.X0 + Room.Width - 2, Room.Y0 + 1) + Height);
			AddTorch(CellLocation(Room.X0 + 1, Room.Y0 + Room.Length - 2) + Height);
		}
		if (Index > 0)
		{
			const FAshenRoom& Previous = Layout.Rooms[Index - 1];
			AddTorch(CellLocation((Room.CenterX() + Previous.CenterX()) / 2, (Room.CenterY() + Previous.CenterY()) / 2) + Height);
		}
	}
}

void AAshenFloor::BuildClimbs()
{
	// What the feet meet is a plain slope and plain slabs, unseen under the carved pieces.
	Stairs->SetVisibility(false);
	auto Slab = [this](const FVector& From, const FVector& To, const FVector& Aside, double Wide, double Thick)
	{
		const FVector Along = (To - From).GetSafeNormal(), Up = (Along ^ Aside).GetSafeNormal() * (((Along ^ Aside).Z < 0.0) ? -1.0 : 1.0);
		Stairs->AddInstance(FTransform(FRotationMatrix::MakeFromXZ(Along, Up).ToQuat(), (From + To) * 0.5 - Up * Thick * 0.5, FVector((To - From).Size(), Wide, Thick) / 100.0), true);
	};
	const double Half = CellSize * 0.5;
	for (int32 Y = 0; Y < FAshenFloorLayout::SizeY; ++Y)
	{
		for (int32 X = 0; X < FAshenFloorLayout::SizeX; ++X)
		{
			const FIntPoint Climb = Layout.Climb(X, Y);
			if (Climb == FIntPoint::ZeroValue)
			{
				continue;
			}
			const FVector Way(Climb.Y, Climb.X, 0.0), Middle = CellLocation(X, Y), Rise(0.0, 0.0, FAshenFloorLayout::Rise * CellSize * 0.25);
			Slab(Middle - Way * Half - Rise + FVector(0.0, 0.0, 5.0), Middle + Way * Half + Rise + FVector(0.0, 0.0, 5.0), FVector::UpVector ^ Way, CellSize, 30.0);
		}
	}
	for (const FAshenGallery& Each : Layout.Galleries)
	{
		const FVector Along(Each.Along.Y, Each.Along.X, 0.0), Out(Each.ToWall.Y, Each.ToWall.X, 0.0), Foot = CellLocation(Each.From.X, Each.From.Y) + Out * Half - Along * Half;
		const double High = FAshenFloorLayout::GalleryRise * CellSize, Deep = GalleryDeep * CellSize * 0.56;
		const FVector Lane = -Out * Deep * 0.5, Up = FVector::UpVector;
		Slab(Foot + Lane + Up * 5.0, Foot + Lane + Along * CellSize * 3.0 + Up * (High + 5.0), Out, Deep, 24.0);
		// Solid under the stair, so nobody walks through it.
		for (int32 Step = 1; Step < 3; ++Step)
		{
			const FVector A = Foot + Along * CellSize * Step, B = A + Along * CellSize - Out * Deep + Up * (High * Step / 3.0 - 20.0);
			AddBlock(Stairs, A.ComponentMin(B), A.ComponentMax(B));
		}
		const FVector Begin = Foot + Along * CellSize * 3.0 + Up * High, End = Foot + Along * (CellSize * (Each.Last + 1) - 6.0) + Up * High;
		Slab(Begin + Lane - Along * 4.0, End + Lane, Out, Deep, 40.0);
		// The balustrade, and the end of the walk. Shots and sight pass between its posts.
		const FVector Rail = -Out * Deep;
		for (const TPair<FVector, FVector>& Edge : { TPair<FVector, FVector>(Begin + Rail, End + Rail - Out * 16.0), TPair<FVector, FVector>(End, End + Along * 14.0 + Rail) })
		{
			const FVector A = Edge.Key, B = Edge.Value + Up * 100.0;
			AddBlock(Kerbs, A.ComponentMin(B), A.ComponentMax(B));
		}
	}
}

void AAshenFloor::BeginPlay()
{
	Super::BeginPlay();

	if (const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		FloorNumber = FMath::Max(1, UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("Floor"), 1));
		// A raid has a field of its own, and wants nothing of the dungeon.
		if (const FString Raid = UGameplayStatics::ParseOption(GameMode->OptionsString, TEXT("Raid")); FAshenRaidDef::Of(*Raid))
		{
			if (AAshenRaid* Field = GetWorld()->SpawnActor<AAshenRaid>())
			{
				Field->Begin(*Raid, UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("Full"), 0), FloorNumber, MonsterClass, BossClass);
			}
			Destroy();
			return;
		}
	}

	// Every descent finds the floor laid out anew, unless a layout is asked for.
	int32 LayoutSeed = Seed + (FloorNumber - 1) * 7919 + FMath::RandHelper(100000);
	if (const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		LayoutSeed = UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("Layout"), LayoutSeed);
	}
	if (const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		AskedPlace = UGameplayStatics::ParseOption(GameMode->OptionsString, TEXT("Place"));
	}
	Build(LayoutSeed);
	RaiseGates();
	PlaceNodes();
	UntilWater = 1.5f;
	PlacePads();
	PlanPacks();
	LayHunt(LayoutSeed);
	if (UAshenGame* Game = UAshenGame::Get(this))
	{
		Game->ReachFloor(FloorNumber);
		if (Game->Hero().DishFloors > 0)
		{
			--Game->Hero().DishFloors;
		}
		if (Game->Hero().Meal > 0)
		{
			--Game->Hero().Meal;
			Game->Save();
		}
	}
	Say(IsGuardians(FloorNumber) ? FString(TEXT("The Guardian of this floor waits beyond the hall. Nothing opens the gate but its death.")) : Wilds ? FString::Printf(TEXT("%s. %s"), Wilds->Name, Wilds->Words) : FString::Printf(TEXT("%s. Clear the packs, and the gate at the far end opens."), ZoneHere().Name));
}

void AAshenFloor::PlacePlayer(APawn* Player)
{
	// With no wall at the back the camera hangs further off, and must clear the gate.
	const FVector Location = GetStartLocation() + FVector(Wilds ? CellSize * 2.4f : 0.f, 0.f, Player->GetSimpleCollisionHalfHeight() + 5.f);
	const FTransform Start(FRotator::ZeroRotator, Location);
	Player->SetActorLocationAndRotation(Location, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);

	if (APlayerController* Controller = Cast<APlayerController>(Player->GetController()))
	{
		Controller->SetControlRotation(FRotator(-10.f, 0.f, 0.f));

		// The Blueprint controller remembers where to respawn the player.
		if (UFunction* SetRespawn = Controller->FindFunction(TEXT("Set Respawn Transform")))
		{
			FTransform Parameters = Start;
			Controller->ProcessEvent(SetRespawn, &Parameters);
		}
	}
}

void AAshenFloor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (FNode& Node : Nodes)
	{
		// A lid goes back on its hinge, and what is inside comes into the light.
		if (Node.Kind == 4 && Node.bTaken && Node.Lid.IsValid() && Node.Open < 1.f)
		{
			Node.Open = FMath::Min(Node.Open + DeltaSeconds / 0.7f, 1.f);
			const float U = Node.Open, Way = 1.f - FMath::Square(1.f - U) * FMath::Cos(U * 7.f);
			Node.Lid->SetRelativeRotation(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(108.f * Way)));
		}
	}
	if (UntilWater > 0.f)
	{
		UntilWater -= DeltaSeconds;
		const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
		if (UntilWater <= 0.f && Hero)
		{
			AAshenFishSpot::Scatter(GetWorld(), Hero->GetActorLocation() + FVector(3500.0, 0.0, 0.0), 9000.f, 3);
		}
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player || bDescending)
	{
		return;
	}
	if (!bPlayerPlaced)
	{
		bPlayerPlaced = true;
		PlacePlayer(Player);
		return;
	}

	const FVector Location = Player->GetActorLocation();
	if (Location.Z < FallLimit && AshenCombat::IsAlive(Player))
	{
		UGameplayStatics::ApplyDamage(Player, 10000.f, nullptr, this, nullptr);
	}

	Monsters.RemoveAll([](const ACharacter* Monster) { return !IsValid(Monster); });
	for (ACharacter* Monster : Monsters)
	{
		if (Monster->GetActorLocation().Z < FallLimit && AshenCombat::IsAlive(Monster))
		{
			UGameplayStatics::ApplyDamage(Monster, 10000.f, nullptr, this, nullptr);
		}
	}

	// Gold and gear for each monster that has died.
	if (UAshenGame* Game = UAshenGame::Get(this))
	{
		for (ACharacter* Monster : Monsters)
		{
			if (!AshenCombat::IsAlive(Monster) && !Rewarded.Contains(Monster))
			{
				Rewarded.Add(Monster);
				PackSlain += Monster->ActorHasTag(TEXT("AshenPack")) ? 1 : 0;
				if (Monster == Boss && !IsGuardians(FloorNumber))
				{
					Game->Hero().Uniques.AddUnique(BossName);
				}
				const UAshenMonsterComponent* Slain = Monster->FindComponentByClass<UAshenMonsterComponent>();
				FString Won = Game->Reward(FloorNumber, Monster == Boss, Slain ? Slain->Role : NAME_None, Slain ? Slain->Race : NAME_None, Slain && Slain->bLeads, Slain && Slain->Level > 0 ? AshenRanks::Worth(Slain->Above) : 1.f);
				if (Slain && Slain->Kin)
				{
					++Game->Hero().Slain.FindOrAdd(Slain->Kin->Page());
				}
				if (Monster == Boss && IsGuardians(FloorNumber))
				{
					Won += TEXT("   ") + Game->GuardianSpoils(FloorNumber);
				}
				Say(Won);
			}
		}
	}

	MindHunt(DeltaSeconds, Cast<ACharacter>(Player));
	WakeRooms(Location);

	if (!bStairsOpen && (IsGuardians(FloorNumber) ? bBossSpawned && !AshenCombat::IsAlive(Boss) : FoesLeft() <= 0))
	{
		OpenStairs();
	}

	const FVector Offset = Location - GetStairsLocation();
	if (bStairsOpen && FMath::Abs(Offset.Y) < 190.0 && FMath::Abs(Offset.X) < 60.0 && AshenCombat::IsAlive(Player))
	{
		bDescending = true;
		if (const APlayerController* Controller = Cast<APlayerController>(Player->GetController()); Controller && Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(0.f, 1.f, 0.2f, FLinearColor::Black, false, true);
		}
		if (UAshenGame* Game = UAshenGame::Get(this))
		{
			Game->ReachFloor(FloorNumber + 1);
		}
		if (TownAfter(FloorNumber))
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true, FString::Printf(TEXT("Next=%d"), FloorNumber + 1));
			return;
		}
		const FString Level = UGameplayStatics::GetCurrentLevelName(this, true);
		UGameplayStatics::OpenLevel(this, FName(*Level), true, FString::Printf(TEXT("Floor=%d"), FloorNumber + 1));
		return;
	}
	// Now and then something waits at the threshold.
	if (bStairsOpen && !bAmbushed && !IsGuardians(FloorNumber) && Offset.Size2D() < 1250.0)
	{
		bAmbushed = true;
		if (FMath::FRand() < (FloorNumber < 3 ? 0.15f : 0.25f))
		{
			const FAshenFloorRow Line = AshenData::Row<FAshenFloorRow>(TEXT("DT_Floors"), Lineup());
			const FName Race = Line.Races.IsEmpty() ? FName(TEXT("skeleton")) : Line.Races[FMath::RandHelper(Line.Races.Num())];
			for (int32 Index = 0; Index < (FloorNumber >= 6 ? 3 : 2); ++Index)
			{
				Become(SpawnMonster(MonsterClass, GetStairsLocation() + FVector(-260.f, (Index - 1) * 170.f, 0.f), 1.f), Race, PickRole(FloorNumber));
			}
			const TCHAR* Words[] = { TEXT("The gate is guarded! Shapes lunge from the dark!"), TEXT("An ambush at the exit! Hold your ground!"), TEXT("Something was waiting by the gate...") };
			Say(Words[FMath::RandHelper(3)]);
		}
	}
	// The rune circles carry whoever steps on one to the other.
	PadRest -= DeltaSeconds;
	for (int32 Index = 0; Index < Pads.Num() && Pads.Num() == 2; ++Index)
	{
		if (PadRest <= 0.f && FVector::Dist2D(Location, Pads[Index]) < 85.0)
		{
			PadRest = 3.5f;
			Player->SetActorLocation(Pads[1 - Index] + FVector(0.f, 0.f, Player->GetSimpleCollisionHalfHeight() + 6.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (UAshenKitComponent* Kit = Player->FindComponentByClass<UAshenKitComponent>())
			{
				Kit->GatherCompany();
			}
			Say(TEXT("The rune circle carries you across the floor"));
		}
	}
	UntilChart -= DeltaSeconds;
	if (UntilChart <= 0.f)
	{
		UntilChart = 0.25f;
		const int32 HX = FMath::FloorToInt(Location.Y / CellSize + FAshenFloorLayout::SizeX / 2), HY = FMath::FloorToInt(Location.X / CellSize);
		for (int32 DY = -7; DY <= 7; ++DY)
		{
			for (int32 DX = -7; DX <= 7; ++DX)
			{
				if (DX * DX + DY * DY <= 50 && Layout.Get(HX + DX, HY + DY) != EAshenCell::Wall)
				{
					Seen_.Add((HY + DY) * FAshenFloorLayout::SizeX + HX + DX);
				}
			}
		}
	}
	UntilShade -= DeltaSeconds;
	if (UntilShade <= 0.f)
	{
		UntilShade = 0.6f;
		AshenGrade::Shade(Torches, Location, 2);
	}
	if (Wilds)
	{
		WildWeather(DeltaSeconds);
	}
	else
	{
		Weather(DeltaSeconds);
	}
}

void AAshenFloor::WakeRooms(const FVector& PlayerLocation)
{
	const int32 BossRoom = Layout.Rooms.Num() - 1;

	// Room 0 is the entrance and stays empty.
	for (int32 Index = 1; Index <= BossRoom; ++Index)
	{
		if (WokenRooms.Contains(Index))
		{
			continue;
		}
		const FAshenRoom& Room = Layout.Rooms[Index];
		const FVector Low = CellLocation(Room.X0, Room.Y0);
		const FVector High = CellLocation(Room.X0 + Room.Width - 1, Room.Y0 + Room.Length - 1);
		// Under the sky a pack is seen, and sees, from further off.
		const float Sight = CellSize * (Wilds ? 2.5f : 1.f);
		const FBox2D Bounds(FVector2D(Low.X - Sight, Low.Y - Sight), FVector2D(High.X + Sight, High.Y + Sight));
		if (!Bounds.IsInside(FVector2D(PlayerLocation)))
		{
			continue;
		}

		WokenRooms.Add(Index);
		if (IsGuardians(FloorNumber))
		{
			// He holds his floor alone.
			if (Index == BossRoom)
			{
				SpawnBoss(BossRoom);
			}
			continue;
		}
		if (const TArray<FPack>* Here = Packs.Find(Index))
		{
			for (const FPack& Pack : *Here)
			{
				SpawnPack(Index, Pack);
			}
		}
		if (Index == UniqueRoom)
		{
			SpawnBoss(Index);
		}
	}
}

void AAshenFloor::PlanPacks()
{
	Packs.Reset();
	PackTotal = PackSlain = 0;
	UniqueRoom = INDEX_NONE;
	if (IsGuardians(FloorNumber))
	{
		return;
	}
	// Small packs on the first floors and bigger ones deeper down; the last hall holds more than one.
	const float Density = FloorNumber <= 2 ? 0.55f : FloorNumber <= 4 ? 0.7f : FloorNumber <= 7 ? 0.85f : FloorNumber <= 12 ? 1.f : FloorNumber <= 20 ? 1.15f : 1.3f;
	const FAshenFloorRow Line = AshenData::Row<FAshenFloorRow>(TEXT("DT_Floors"), Lineup());
	const int32 Last = Layout.Rooms.Num() - 1;
	const int32 Command = FloorNumber >= 2 && FMath::FRand() < FMath::Min(0.34f, 0.1f + 0.02f * FloorNumber) ? FMath::RandRange(FMath::Max(1, Last / 2), Last - 1) : INDEX_NONE;
	for (int32 Room = 1; Room <= Last; ++Room)
	{
		const int32 Many = Room < Last ? 1 : FloorNumber <= 4 ? 2 : 3;
		const FIntPoint Offs[] = { FIntPoint(0, 1), FIntPoint(-4, -1), FIntPoint(4, -1) };
		for (int32 Index = 0; Index < Many; ++Index)
		{
			FPack& Pack = Packs.FindOrAdd(Room).AddDefaulted_GetRef();
			Pack.Race = Line.Races.IsEmpty() ? FName(TEXT("skeleton")) : Line.Races[FMath::RandHelper(Line.Races.Num())];
			const int32 Base = FMath::RandRange(3, 6) + (FloorNumber > 8 ? 1 : 0) + (Pack.Race == TEXT("bat") || Pack.Race == TEXT("spider") ? 2 : 0);
			Pack.Count = FMath::Clamp(FMath::RoundToInt(Base * Density), 2, Room == Last ? 7 : 12);
			Pack.bLed = Room == Command;
			Pack.Off = Offs[Index];
			PackTotal += Pack.Count;
		}
	}
	// Somebody with a name may have made a home here. Each is met only until it falls.
	if (FloorNumber >= 2 && FMath::FRand() < FMath::Min(0.4f, 0.1f + 0.03f * FloorNumber))
	{
		int32 Lair = FMath::RandRange(FMath::Max(1, Last / 3), Last - 1);
		UniqueRoom = Lair == Command ? (Lair > 2 ? Lair - 1 : INDEX_NONE) : Lair;
	}
}

void AAshenFloor::SpawnPack(int32 RoomIndex, const FPack& Pack)
{
	const FAshenRoom& Room = Layout.Rooms[RoomIndex];
	for (int32 Count = 0; Count < Pack.Count; ++Count)
	{
		// In the first rooms, on the far half of the centre lanes, which never hold a pit or a pillar.
		const int32 X = Room.CenterX() + Pack.Off.X + Count % 3 - 1;
		const int32 Y = Room.CenterY() + Pack.Off.Y + Count / 3;
		const bool bLeads = Count == 0 && Pack.bLed;
		if (ACharacter* Monster = SpawnMonster(MonsterClass, CellLocation(X, Y), 1.f))
		{
			Monster->Tags.Add(TEXT("AshenPack"));
			Become(Monster, Pack.Race, bLeads ? FName(TEXT("brute")) : PickRole(FloorNumber), bLeads);
		}
		else
		{
			// Never leave the gate waiting for somebody who is not there.
			--PackTotal;
		}
	}
}

int32 AAshenFloor::FoesLeft() const
{
	return bStairsOpen || IsGuardians(FloorNumber) ? 0 : FMath::Max(0, PackTotal - PackSlain - FMath::FloorToInt32(PackTotal * 0.3f));
}

FString AAshenFloor::GateWords() const
{
	const int32 Left = FoesLeft();
	return bStairsOpen ? FString(TEXT("Gate open")) : IsGuardians(FloorNumber) ? FString(TEXT("Slay the Guardian")) : FString::Printf(TEXT("%d %s until the gate opens"), Left, Left == 1 ? TEXT("foe") : TEXT("foes"));
}

ACharacter* AAshenFloor::SpawnMonster(TSubclassOf<ACharacter> Class, const FVector& Floor, float Scale)
{
	if (!Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	const FTransform Transform(FRotator(0.f, 180.f, 0.f), Floor + FVector(0.f, 0.f, 95.f * Scale), FVector(Scale));
	ACharacter* Monster = GetWorld()->SpawnActor<ACharacter>(Class, Transform, Parameters);
	if (Monster)
	{
		Monsters.Add(Monster);
	}
	return Monster;
}

void AAshenFloor::SpawnBoss(int32 InRoom)
{
	const FAshenRoom& Room = Layout.Rooms[InRoom];
	const FAshenCombatantRow Lord = Combatant(TEXT("BoneLord"));

	// Every tenth floor has a named boss; the others are ruled by the floor's first race.
	TArray<FName> Names;
	TArray<FAshenBossRow> Bosses;
	AshenData::Rows(TEXT("DT_Bosses"), Names, Bosses);
	TArray<FName> Named = Names.FilterByPredicate([](FName Name) { return Name.ToString().StartsWith(TEXT("named_")); });
	const FAshenFloorRow Line = AshenData::Row<FAshenFloorRow>(TEXT("DT_Floors"), Lineup());
	if (FloorNumber % 10 == 0 && !Named.IsEmpty())
	{
		BossName = Named[(FloorNumber / 10 - 1) % Named.Num()];
	}
	else
	{
		// One of the named, not yet beaten, and of the kinds that live here if there is one.
		const UAshenGame* Game = UAshenGame::Get(this);
		const bool bMire = Wilds && Wilds->Lie == FAshenWild::ELie::Mire;
		TArray<FName> Pool = Names.FilterByPredicate([&](FName Name)
		{
			return !Name.ToString().StartsWith(TEXT("named_")) && (bMire || Name != TEXT("croc")) && !(Game && const_cast<UAshenGame*>(Game)->Hero().Uniques.Contains(Name));
		});
		if (Pool.IsEmpty())
		{
			return;
		}
		const TArray<FName> Local = Pool.FilterByPredicate([&Line](FName Name) { return Line.Races.Contains(Name); });
		BossName = Local.IsEmpty() ? Pool[FMath::RandHelper(Pool.Num())] : Local[FMath::RandHelper(Local.Num())];
	}
	FAshenBossRow Row = AshenData::Row<FAshenBossRow>(TEXT("DT_Bosses"), BossName);
	// Every tenth floor has its Guardian, always the same one, whose fight can be learned.
	const bool bGuardian = FloorNumber % 10 == 0;
	FString Words;
	if (bGuardian)
	{
		const FAshenGuardianDef& Mine = FAshenGuardianDef::Of(FloorNumber);
		Row.Race = Mine.Race;
		Row.DisplayName = FAshenGuardianDef::NameOn(FloorNumber);
		Row.Title = Mine.Title;
		Row.Colour = Mine.Colour;
		Row.HealthMultiplier = 14.f;
		Words = Mine.Says;
	}
	const FAshenRaceRow Race = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Row.Race);

	Boss = SpawnMonster(BossClass, CellLocation(Room.CenterX(), Room.CenterY()), Lord.Scale * FMath::Clamp(Race.Size, 0.9f, 1.25f) * (bGuardian ? 1.25f : 1.f));
	bBossSpawned = true;
	if (!Boss)
	{
		return;
	}

	// The web game's bosses run from 5 to 8 times a monster's health; named ones more.
	const float Toughness = Row.HealthMultiplier > 0.f ? Row.HealthMultiplier / 6.5f : 1.5f;
	SetHealth(Boss, FMath::RoundToFloat(Lord.Health * Toughness * Deeper(FloorNumber)));

	UAshenMonsterComponent* Look = NewObject<UAshenMonsterComponent>(Boss);
	Look->RegisterComponent();
	Look->DisplayName = Row.Title.IsEmpty() ? Row.DisplayName : Row.DisplayName + TEXT(", ") + Row.Title;
	Look->Race = Row.Race;
	Boss->Tags.Add(TEXT("AshenHeavy"));
	// A Guardian's plain swings are a steady pressure; the danger is in its moves.
	Look->DamageScale = (1.f + 0.07f * (FloorNumber - 1)) * (bGuardian ? 0.7f : 1.f);
	Look->Rank(FloorNumber, bGuardian ? 2 : 1);
	Look->Arms = AshenArmsFor(Row.Race, TEXT("brute"), FloorNumber);
	Look->Dress(FColor::FromHex(Row.Colour));

	if (bGuardian)
	{
		UAshenGuardianComponent* Fight = NewObject<UAshenGuardianComponent>(Boss);
		Fight->CallGuard = [this](FName Kind, int32 Count)
		{
			int32 Alive = 0;
			for (ACharacter* Monster : Monsters)
			{
				Alive += Monster != Boss && AshenCombat::IsAlive(Monster) ? 1 : 0;
			}
			for (int32 Index = 0; Boss && Index < Count && Alive + Index < 9; ++Index)
			{
				const FVector Off = FRotator(0.f, 360.f * Index / Count, 0.f).Vector() * 408.f;
				FVector At = Boss->GetActorLocation() + Off;
				At.Z = GroundAt(At);
				Become(SpawnMonster(MonsterClass, At, 1.f), Kind, TEXT("grunt"));
			}
		};
		Fight->RegisterComponent();
		const FVector Low = CellLocation(Room.X0, Room.Y0), High = CellLocation(Room.X0 + Room.Width - 1, Room.Y0 + Room.Length - 1);
		Fight->Begin(FloorNumber, FVector((Low.X + High.X) / 2.0, (Low.Y + High.Y) / 2.0, Low.Z), FVector2D(High.X - Low.X + CellSize, High.Y - Low.Y + CellSize) / 2.0, MonsterClass);
		return;
	}
	UAshenBossComponent* Brain = NewObject<UAshenBossComponent>(Boss);
	Brain->SlamDamage = Lord.SlamDamage;
	Brain->SlamRadius = Lord.SlamRadius;
	Brain->SlamWindUp = Lord.SlamWindUp;
	Brain->SlamInterval = Lord.SlamInterval;
	Brain->Skills = Row.Skills;
	Brain->Summon = [this](int32 Count) { CallMinions(Count); };
	Brain->WarningMaterial = DangerMaterial;
	Brain->OnPhaseChanged.AddUObject(this, &AAshenFloor::OnBossPhaseChanged);
	Brain->RegisterComponent();
	AshenVoice::Play(this, TEXT("danger"));
	Say(Look->DisplayName + (Words.IsEmpty() ? FString(IsGuardians(FloorNumber) ? TEXT(" rises. Step out of the red circles.") : TEXT(" has made a lair here. Step out of the red circles.")) : TEXT(": \"") + Words + TEXT("\"")));
}

FName AAshenFloor::Lineup() const
{
	// As the web game does it: tenth floors repeat the ninth, and past 29 the twenties come round again.
	int32 Floor = FMath::Max(FloorNumber, 1);
	if (Floor % 10 == 0)
	{
		--Floor;
	}
	if (Floor > 29)
	{
		Floor = 21 + (Floor - 21) % 9;
		if (Floor % 10 == 0)
		{
			++Floor;
		}
	}
	return FName(*FString::Printf(TEXT("F%d"), Floor));
}

void AAshenFloor::Become(ACharacter* Monster, FName RaceName, FName RoleName, bool bLeads)
{
	if (!Monster)
	{
		return;
	}
	const FAshenRaceRow Race = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), RaceName);
	const FAshenMonsterRoleRow Stats = AshenData::Row<FAshenMonsterRoleRow>(TEXT("DT_MonsterRoles"), RoleName);
	const FAshenCombatantRow Base = Combatant(TEXT("Skeleton"));

	const FAshenKin* Kin = Monster->FindComponentByClass<UAshenBossComponent>() ? nullptr : FAshenKin::Pick(RaceName, FloorNumber, Wilds ? FString(Wilds->Name) : FString(ZoneHere().Name));
	// The role table's grunt (22 health, 58 speed, 5 damage) is the game's skeleton.
	const float Health = Base.Health * (Stats.Health > 0.f ? Stats.Health / 22.f : 1.f) * Race.HealthMod * Deeper(FloorNumber) * (bLeads ? 2.6f : 1.f);
	SetHealth(Monster, FMath::Max(1.f, FMath::RoundToFloat(Health)));

	const float Size = FMath::Clamp(Race.Size * (bLeads ? 1.4f : RoleName == TEXT("brute") ? 1.25f : 1.f), 0.7f, 1.7f);
	Monster->SetActorScale3D(FVector(Size));
	UCharacterMovementComponent* Movement = Monster->GetCharacterMovement();
	const float Pace = (Stats.Speed > 0.f ? Stats.Speed / 58.f : 1.f) * Race.SpeedMod * (Kin ? Kin->Pace : 1.f);
	Movement->MaxWalkSpeed = FMath::Clamp(Movement->MaxWalkSpeed * Pace, 180.f, 750.f);

	UAshenMonsterComponent* Look = NewObject<UAshenMonsterComponent>(Monster);
	Look->RegisterComponent();
	const FString* Title = Race.RoleNames.Find(RoleName);
	FString RoleTitle = Title ? *Title : RoleName.ToString();
	RoleTitle[0] = FChar::ToUpper(RoleTitle[0]);
	Look->Arms = AshenArmsFor(RaceName, RoleName, FloorNumber);
	if (RaceName == TEXT("skeleton") && !Look->Arms.Title.IsEmpty())
	{
		RoleTitle = Look->Arms.Title;
	}
	static const TMap<FName, FString> Leaders = { { TEXT("goblin"), TEXT("Goblin Captain") }, { TEXT("skeleton"), TEXT("Bone Commander") }, { TEXT("orc"), TEXT("Orc General") }, { TEXT("wraith"), TEXT("Wraith Warden") },
		{ TEXT("wolf"), TEXT("Alpha") }, { TEXT("spider"), TEXT("Weaver") }, { TEXT("bat"), TEXT("Bat Lord") }, { TEXT("slime"), TEXT("King Ooze") }, { TEXT("cultist"), TEXT("Cult Master") }, { TEXT("golem"), TEXT("Colossus") } };
	const FString* Leader = Leaders.Find(RaceName);
	Look->bLeads = bLeads;
	Look->DisplayName = bLeads ? (Leader ? **Leader : *(TEXT("Elder ") + Race.DisplayName)) : *(Race.DisplayName + TEXT(" ") + RoleTitle);
	Look->Kin = Kin;
	if (Kin)
	{
		Look->DisplayName = Kin->Names[bLeads || RoleName == TEXT("brute") ? 1 : 0];
	}
	if (bLeads)
	{
		Monster->Tags.Add(TEXT("AshenHeavy"));
	}
	Look->Race = RaceName;
	Look->Homeland = !Wilds ? FName() : Wilds->bPeak ? FName(TEXT("snow")) : FName(Wilds->Key);
	Look->Role = RoleName;
	Look->ChaseSpeed = 300.f * Pace;
	Look->DamageScale = FMath::Sqrt(Stats.Damage > 0.f ? Stats.Damage / 5.f : 1.f) * Race.DamageMod * (bLeads ? 1.3f : 1.f) * Look->Arms.Damage * (1.f + 0.07f * (FloorNumber - 1));
	// Its level and rank; its health and its harm follow from them.
	Look->Rank(FloorNumber, 0);
	Look->Dress(bLeads ? FColor(255, 176, 60) : FColor::FromHex(Race.Colour));
}

ACharacter* AAshenFloor::AddMonster(FName Race, const FVector& At)
{
	ACharacter* Monster = SpawnMonster(MonsterClass, At, 1.f);
	Become(Monster, Race, TEXT("grunt"));
	return Monster;
}

void AAshenFloor::CallMinions(int32 Count)
{
	if (!Boss)
	{
		return;
	}
	// Never more than a roomful at once.
	int32 Alive = 0;
	for (ACharacter* Monster : Monsters)
	{
		Alive += Monster != Boss && AshenCombat::IsAlive(Monster) ? 1 : 0;
	}
	const FAshenBossRow Row = AshenData::Row<FAshenBossRow>(TEXT("DT_Bosses"), BossName);
	for (int32 Index = 0; Index < Count && Alive + Index < 8; ++Index)
	{
		FVector At = Boss->GetActorLocation();
		At.Y += (Index % 2 == 0 ? -1.f : 1.f) * (250.f + Index / 2 * 120.f);
		At.Z = GroundAt(At);
		const FName Race = Row.Minions.IsEmpty() ? Row.Race : Row.Minions[FMath::RandHelper(Row.Minions.Num())];
		Become(SpawnMonster(MonsterClass, At, 1.f), Race, TEXT("grunt"));
	}
}

void AAshenFloor::OnBossPhaseChanged(int32 Phase)
{
	const FAshenBossRow Row = AshenData::Row<FAshenBossRow>(TEXT("DT_Bosses"), BossName);
	Say(FString::Printf(TEXT("%s: phase %d"), *Row.DisplayName, Phase));
	// Each new phase calls minions, on alternating sides of the boss.
	CallMinions(Combatant(TEXT("BoneLord")).MinionsPerPhase);
}

void AAshenFloor::OpenStairs()
{
	bStairsOpen = true;
	AshenVoice::Play(this, TEXT("gate"));
	if (WayOut)
	{
		WayOut->SetOpen(true);
	}
	Say(IsGuardians(FloorNumber) ? TEXT("The Guardian has fallen. The gate leads up to town: rest, and go on from there.") : TownAfter(FloorNumber) ? TEXT("The seal weakens. The way opens at the far end, and town lies beyond it.") : TEXT("The seal weakens. The way down opens at the far end."));
}

void AAshenFloor::Say(const FString& Message) const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (const UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->Tell(Message, 6.f);
	}
}

ACharacter* AAshenFloor::AddNamed(int32 Room)
{
	SpawnBoss(FMath::Clamp(Room, 0, Layout.Rooms.Num() - 1));
	return Boss;
}

FAshenBossView AAshenFloor::BossView() const
{
	const UAshenBossComponent* Brain = IsValid(Boss) ? Boss->FindComponentByClass<UAshenBossComponent>() : nullptr;
	return Brain ? Brain->View() : FAshenBossView();
}

void AAshenFloor::LayHunt(int32 LayoutSeed)
{
	Hunted = nullptr;
	HuntRoom = INDEX_NONE;
	const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	const bool bAsked = GameMode && UGameplayStatics::GetIntOption(GameMode->OptionsString, TEXT("Hunt"), 0) > 0;
	// A.D's odds: hardly ever on the first floors, and one floor in twelve at the bottom.
	const int32 F = FloorNumber;
	const float Odds = F >= 95 ? .08f : F >= 75 ? .06f : F >= 55 ? .04f : F >= 40 ? .025f : F >= 25 ? .012f : F >= 10 ? .006f : F >= 3 ? .003f : 0.f;
	if (IsGuardians(FloorNumber) || Layout.Rooms.Num() < 5 || (!bAsked && FMath::FRand() >= Odds))
	{
		return;
	}
	int32 Best = 0;
	for (int32 Room = FMath::Max(2, Layout.Rooms.Num() / 3); Room < Layout.Rooms.Num() - 1; ++Room)
	{
		if (Room != UniqueRoom && Layout.Rooms[Room].Width * Layout.Rooms[Room].Length > Best)
		{
			Best = Layout.Rooms[Room].Width * Layout.Rooms[Room].Length;
			HuntRoom = Room;
		}
	}
	if (HuntRoom == INDEX_NONE)
	{
		return;
	}
	// Nothing else dens where it sleeps.
	if (const TArray<FPack>* Others = Packs.Find(HuntRoom))
	{
		for (const FPack& Each : *Others)
		{
			PackTotal -= Each.Count;
		}
		Packs.Remove(HuntRoom);
	}
	const TCHAR* Kinds[] = { TEXT("orc"), TEXT("minotaur"), TEXT("wraith"), TEXT("cultist"), TEXT("bear"), TEXT("skeleton"), TEXT("golem"), TEXT("gobtaur") };
	Hunted = SpawnMonster(MonsterClass, GetRoomLocation(HuntRoom), 1.f);
	if (Hunted)
	{
		Become(Hunted, FName(Kinds[FMath::RandHelper(UE_ARRAY_COUNT(Kinds))]), TEXT("brute"), true);
		if (UAshenMonsterComponent* Look = Hunted->FindComponentByClass<UAshenMonsterComponent>())
		{
			Look->Dread(FloorNumber);
		}
	}
}

void AAshenFloor::MindHunt(float DeltaSeconds, ACharacter* Player)
{
	UAshenMonsterComponent* Look = IsValid(Hunted) ? Hunted->FindComponentByClass<UAshenMonsterComponent>() : nullptr;
	UAshenKitComponent* Kit = Player ? Player->FindComponentByClass<UAshenKitComponent>() : nullptr;
	if (!Look || !Kit || bHuntPaid)
	{
		return;
	}
	const FString Name = Look->DisplayName;
	if (HuntTold > 0.f && (HuntTold -= DeltaSeconds) <= 0.f)
	{
		Kit->Tell(FString::Printf(TEXT("SSS HUNT: %s sleeps on this floor. You need not fight it. If you do, bring everything."), *Name), 8.f);
		Kit->Shake(0.8f);
		AshenVoice::Play(this, TEXT("v_big_call"), 0.8f);
	}
	if (!AshenCombat::IsAlive(Hunted))
	{
		bHuntPaid = true;
		if (UAshenGame* Game = UAshenGame::Get(this))
		{
			// By far the best hoard there is, however shallow the floor.
			const int32 Deep = FMath::Max(FloorNumber, 30);
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const FAshenItem Piece = Index < 4 ? Game->MakeItem(Deep, true, true, 3) : Game->MakeSetPiece(Deep);
				if (Game->Hero().Bag.Num() < Game->BagSpace())
				{
					Game->Hero().Bag.Add(Piece);
				}
				else
				{
					Game->Hero().Gold += 4000;
				}
			}
			Game->Gain(TEXT("core"), 6);
			Game->Gain(TEXT("ess"), 12);
			Game->Gain(TEXT("heartbloom"), 10);
			Game->Gain(TEXT("starlily"), 10);
			Game->Gain(TEXT("starmetal"), 5);
			++Game->Hero().Potions.FindOrAdd(TEXT("fe"));
			const int32 Coins = 60000 + 2500 * FloorNumber;
			Game->Hero().Gold += Coins;
			Game->Save();
			Kit->Tell(FString::Printf(TEXT("%s is slain! Its hoard is yours: %d Cinders, a Phoenix Feather, legendary gear and rare materials."), *Name, Coins), 9.f);
		}
		const FAshenLook Gold = FAshenLook::Of(TEXT("Holy"));
		for (int32 Index = 0; Index < 5; ++Index)
		{
			AAshenSparks::Play(GetWorld(), Hunted->GetActorLocation() + FVector(FMath::FRandRange(-220.f, 220.f), FMath::FRandRange(-160.f, 160.f), 0.f), EAshenSpell::Nova, 300.f, 0.f, nullptr, &Gold);
		}
		Kit->Shake(1.4f);
		AshenVoice::Play(this, TEXT("master"));
		return;
	}
	const float Far = FVector::Dist(Player->GetActorLocation(), Hunted->GetActorLocation());
	const double Now = AshenCombat::GetNumber(Hunted, TEXT("Current HP")), Most = FMath::Max(AshenCombat::GetNumber(Hunted, TEXT("Max HP"), 1.0), 1.0);
	if (!bHuntAwake)
	{
		if (Now < Most - 0.5 || Far < 620.f)
		{
			bHuntAwake = true;
			Look->bHeld = false;
			Look->Stun = 0.f;
			Kit->Tell(Name + TEXT(" WAKES."), 5.f);
			Kit->Shake(1.4f);
			AshenVoice::PlayAt(this, TEXT("v_big_call"), Hunted->GetActorLocation(), 1.f);
			const FAshenLook Gold = FAshenLook::Of(TEXT("Holy"));
			AAshenSparks::Play(GetWorld(), Hunted->GetActorLocation(), EAshenSpell::Nova, 600.f, 0.f, nullptr, &Gold);
			return;
		}
		Look->bHeld = true;
		UntilSnore -= DeltaSeconds;
		if (UntilSnore <= 0.f && Far < 2200.f)
		{
			UntilSnore = 1.1f;
			FAshenMeter::Of().Word(Hunted->GetActorLocation() + FVector(0.0, 0.0, Hunted->GetSimpleCollisionHalfHeight() + 30.0), TEXT("z"), FLinearColor(0.79f, 0.71f, 0.42f), GetWorld()->GetTimeSeconds(), 16.f);
		}
		return;
	}
	// Run far enough and it goes home, and heals.
	HuntFar = Far > 3500.f ? HuntFar + DeltaSeconds : 0.f;
	if (HuntFar > 5.f)
	{
		const double Mended = FMath::Min(Most, Now + Most * 0.06 * DeltaSeconds);
		AshenCombat::SetNumber(Hunted, TEXT("Current HP"), Mended);
		if (Mended >= Most)
		{
			Hunted->TeleportTo(GetRoomLocation(HuntRoom) + FVector(0.0, 0.0, Hunted->GetSimpleCollisionHalfHeight() + 6.0), Hunted->GetActorRotation());
			bHuntAwake = false;
			HuntFar = 0.f;
		}
	}
}
