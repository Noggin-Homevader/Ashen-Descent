#include "AshenShop.h"

#include "AshenDyes.h"
#include "AshenGrade.h"
#include "AshenSave.h"
#include "AshenTown.h"
#include "AshenVillager.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FPlanShops
	{
		TArray<TSharedPtr<FJsonObject>> Shops;
		TArray<AAshenShop::FDoor> Doors;
		double Scale = 4.4668;
		bool bRead = false;
	};

	double ShopCell(const TArray<TSharedPtr<FJsonValue>>& Row, int32 Index)
	{
		return Row.IsValidIndex(Index) ? Row[Index]->AsNumber() : 0.0;
	}

	const FPlanShops& ShopPlan()
	{
		// The same doors in every town, with other names over them and other rooms behind.
		static FPlanShops Every[AAshenTown::Towns];
		FPlanShops& Plans = Every[AAshenTown::Standing()];
		if (Plans.bRead)
		{
			return Plans;
		}
		Plans.bRead = true;
		FString Text;
		TSharedPtr<FJsonObject> Root;
		const FString Path = FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Town") / (AAshenTown::Standing() ? FString::Printf(TEXT("shops%d.json"), AAshenTown::Standing()) : FString(TEXT("shops.json")));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("Ashen: the shops' plan cannot be read from %s"), *Path);
			return Plans;
		}
		Plans.Scale = Root->GetNumberField(TEXT("scale"));
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("shops")))
		{
			const TSharedPtr<FJsonObject> One = Each->AsObject();
			const TArray<TSharedPtr<FJsonValue>>& At = One->GetArrayField(TEXT("door"));
			AAshenShop::FDoor& Door = Plans.Doors.AddDefaulted_GetRef();
			Door.Id = FName(One->GetStringField(TEXT("id")));
			Door.Title = One->GetStringField(TEXT("title"));
			Door.At = FVector((1500.0 - ShopCell(At, 1)) * Plans.Scale, (ShopCell(At, 0) - 1700.0) * Plans.Scale, ShopCell(At, 2) * Plans.Scale);
			Door.StreetYaw = ShopCell(At, 3) > 0.0 ? 90.f : -90.f;
			Plans.Shops.Add(One);
		}
		return Plans;
	}
}

AAshenShop::AAshenShop()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

const TArray<AAshenShop::FDoor>& AAshenShop::Doors()
{
	return ShopPlan().Doors;
}

FVector AAshenShop::Place(double X, double Z, double Up) const
{
	return FVector((Deep / 2.0 - Z) * Scale, (X - Wide / 2.0) * Scale, Up * Scale);
}

UStaticMeshComponent* AAshenShop::Model(const FString& Name, bool bSolid, bool bShadow)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Shops/%s/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name, *Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetStaticMesh(Mesh);
	Piece->SetupAttachment(RootComponent);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Piece->SetCastShadow(bShadow);
	Piece->RegisterComponent();
	return Piece;
}

namespace
{
	/** How each of the new rooms is laid out: written by the script that builds them. */
	TSharedPtr<FJsonObject> RoomPlan(FName Id)
	{
		static TMap<FName, TSharedPtr<FJsonObject>> Rooms;
		if (Rooms.IsEmpty())
		{
			FString Text;
			TSharedPtr<FJsonObject> Root;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Town/rooms.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid())
			{
				for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("rooms")))
				{
					Rooms.Add(FName(Each->AsObject()->GetStringField(TEXT("id"))), Each->AsObject());
				}
			}
		}
		return Rooms.FindRef(Id);
	}
}

UStaticMeshComponent* AAshenShop::Craft(const FString& Name, bool bSolid)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetStaticMesh(Mesh);
	Piece->SetupAttachment(RootComponent);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Piece->RegisterComponent();
	if (UMaterialInstanceDynamic* Own = Piece->CreateDynamicMaterialInstance(0))
	{
		// Each town's own stone, and its own light in the glass and the runes.
		static const TCHAR* Stones[] = { TEXT("FFF4E4"), TEXT("D4E8FF"), TEXT("B09A90"), TEXT("D0E0C0"), TEXT("C8E4E0"), TEXT("FFFFFF") };
		static const TCHAR* Glass[] = { TEXT("8AC8FF"), TEXT("A8E8FF"), TEXT("FF8A3A"), TEXT("6AFFC0"), TEXT("5AE8FF"), TEXT("D8B0FF") };
		const int32 Town = AAshenTown::Standing() % 6;
		Own->SetVectorParameterValue(TEXT("Tint"), FLinearColor(FColor::FromHex(Stones[Town])));
		Own->SetVectorParameterValue(TEXT("Gem"), FLinearColor(FColor::FromHex(Glass[Town])));
		Own->SetScalarParameterValue(TEXT("GemPower"), 1.1f);
		Own->SetVectorParameterValue(TEXT("Rune"), Shop == TEXT("smi") ? FLinearColor(1.f, 0.3f, 0.06f) : Shop == TEXT("charnel") ? FLinearColor(0.25f, 1.f, 0.55f) : FLinearColor(0.45f, 0.55f, 1.f));
		Own->SetScalarParameterValue(TEXT("Loose"), 0.f);
	}
	return Piece;
}

const AAshenShop::FBench* AAshenShop::BenchAt(const FVector& Location) const
{
	const FBench* Found = nullptr;
	double Nearest = 1.0;
	const bool bKeeper = AtCounter(Location);
	for (const FBench& Each : Benches)
	{
		// Whoever stands at the counter is spoken to first, and offers what lies on it.
		if (bKeeper && Each.Tab != TEXT("Stash") && FVector::Dist2D(Each.At, Counter) < 240.0)
		{
			continue;
		}
		const double Share = FVector::Dist2D(Location, GetActorLocation() + Each.At) / FMath::Max(Each.Reach, 1.f);
		if (Share < Nearest)
		{
			Nearest = Share;
			Found = &Each;
		}
	}
	return Found;
}

bool AAshenShop::Furnish(FName Id)
{
	const FPlanShops& Plans = ShopPlan();
	const int32 Which = Plans.Doors.IndexOfByPredicate([Id](const FDoor& Door) { return Door.Id == Id; });
	if (Which == INDEX_NONE)
	{
		return false;
	}
	const TSharedPtr<FJsonObject> One = Plans.Shops[Which];
	Shop = Id;
	Scale = Plans.Scale;
	Title = One->GetStringField(TEXT("title"));
	Keeper = One->GetStringField(TEXT("keeper"));
	Trade = One->GetStringField(TEXT("trade"));
	Quote = One->GetStringField(TEXT("quote"));
	Business = static_cast<int32>(One->GetNumberField(TEXT("page")));
	Wide = One->GetNumberField(TEXT("W"));
	Deep = One->GetNumberField(TEXT("H"));
	const TSharedPtr<FJsonObject> Room = RoomPlan(Id);
	if (Room.IsValid() && Craft(TEXT("room_") + Id.ToString(), true))
	{
		bNew = true;
		Wide = Room->GetNumberField(TEXT("W"));
		Deep = Room->GetNumberField(TEXT("H"));
	}
	const TSharedPtr<FJsonObject> Laid = bNew ? Room : One;

	const FString Stem = (AAshenTown::Standing() ? FString::Printf(TEXT("t%d_shop_"), AAshenTown::Standing()) : FString(TEXT("shop_"))) + Id.ToString();
	if (!bNew && !Model(Stem + TEXT("_room"), true, true))
	{
		UE_LOG(LogTemp, Error, TEXT("Ashen: the room %s has no model"), *Stem);
		return false;
	}
	if (!bNew)
	{
		Model(Stem + TEXT("_wares"), false, true);
		Model(Stem + TEXT("_moving"), false, false);
	}
	// The camera may rise past the beams, but nothing else does.
	if (UStaticMeshComponent* Roof = bNew ? Craft(TEXT("roof_") + Id.ToString(), true) : Model(Stem + TEXT("_roof"), true, true))
	{
		Roof->SetCollisionResponseToAllChannels(ECR_Ignore);
		Roof->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	}

	auto Block = [this](const FVector& A, const FVector& B)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(RootComponent);
		Box->SetBoxExtent(((B - A) / 2.0).GetAbs());
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->RegisterComponent();
		Box->SetRelativeLocation((A + B) / 2.0);
	};
	for (const TSharedPtr<FJsonValue>& Each : Laid->GetArrayField(TEXT("blocks")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
		Block(Place(ShopCell(Row, 0), ShopCell(Row, 1), -10.0), Place(ShopCell(Row, 2), ShopCell(Row, 3), 120.0));
	}
	// The doorstep ends in the dark: the way out is taken before it.
	Block(Place(-200.0, Deep + 40.0, -40.0), Place(Wide + 200.0, Deep + 52.0, 260.0));
	Block(Place(-200.0, -40.0, -14.0), Place(Wide + 200.0, Deep + 60.0, 0.0));

	auto Lamp = [this](const FVector& At, float Strength, float Far, const FLinearColor& Colour)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = Far;
		Light->LightColor = Colour.ToFColor(true);
		Light->SourceRadius = 10.f;
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetRelativeLocation(At);
		Lamps.Add(Light);
		Glow.Add(Strength);
	};
	// A room with few lamps has each of them burn the brighter, so that no shop is a cellar.
	double Burning = 0.0;
	for (const TSharedPtr<FJsonValue>& Each : Laid->GetArrayField(TEXT("lamps")))
	{
		Burning += ShopCell(Each->AsArray(), 3);
	}
	const double Share = bNew && Burning > 1.0 ? FMath::Clamp(400.0 / Burning, 1.0, 2.8) : 1.0;
	for (const TSharedPtr<FJsonValue>& Each : Laid->GetArrayField(TEXT("lamps")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
		Lamp(Place(ShopCell(Row, 0), ShopCell(Row, 1), ShopCell(Row, 2) + (bNew ? 1.0 : 6.0)), bNew ? FMath::Clamp(ShopCell(Row, 3) * 0.42 * Share, 12.0, 76.0) : 66.0, bNew ? 1150.f : 1800.f, FLinearColor(1.f, 0.6f, 0.27f));
	}
	if (bNew)
	{
		for (const TSharedPtr<FJsonValue>& Each : Laid->GetArrayField(TEXT("stations")))
		{
			const TSharedPtr<FJsonObject> Bench = Each->AsObject();
			Benches.Add({ FName(Bench->GetStringField(TEXT("k"))), Place(Bench->GetNumberField(TEXT("x")), Bench->GetNumberField(TEXT("z")), 0.0), float(Bench->GetNumberField(TEXT("r")) * Scale), Bench->GetStringField(TEXT("tab")), Bench->GetStringField(TEXT("say")) });
		}
	}
	if (bNew && Id == TEXT("sup") && UAshenGame::EmberTown(AAshenTown::Standing()))
	{
		// Between the wall and the way to the door, where nothing else stands.
		const FVector At = Place(200.0, 150.0, 0.0);
		if (UStaticMeshComponent* Table = Craft(TEXT("rekindle_table"), false))
		{
			Table->SetRelativeLocation(At);
			if (UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Table->GetMaterial(0)))
			{
				Own->SetVectorParameterValue(TEXT("Rune"), FLinearColor(1.f, 0.36f, 0.06f));
				Own->SetVectorParameterValue(TEXT("Gem"), FLinearColor(1.f, 0.5f, 0.12f));
			}
			Block(At + FVector(-48.0, -48.0, 0.0), At + FVector(48.0, 48.0, 160.0));
			Lamp(At + FVector(0.0, 0.0, 135.0), 30.f, 620.f, FLinearColor(1.f, 0.42f, 0.12f));
			Benches.Add({ FName(TEXT("ember")), At, 175.f, TEXT("Rekindling"), TEXT("Use the Rekindling Table") });
		}
	}
	if (!bNew)
	{
		// What gives the room its colour: the forge, the cauldron, the hearth.
		const TArray<TSharedPtr<FJsonValue>>& Row = One->GetArrayField(TEXT("hearth"));
		const FLinearColor Colour(FMath::Min(ShopCell(Row, 3), 1.3), FMath::Min(ShopCell(Row, 4), 1.3), FMath::Min(ShopCell(Row, 5), 1.3));
		Lamp(Place(ShopCell(Row, 0), ShopCell(Row, 1), FMath::Max(ShopCell(Row, 2), 34.0)), 120.f, ShopCell(Row, 6) * Scale, Colour / FMath::Max(Colour.GetMax(), 0.1f));
	}
	if (UTextureCube* Soft = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube")))
	{
		USkyLightComponent* Air = NewObject<USkyLightComponent>(this);
		Air->SetupAttachment(RootComponent);
		Air->SetMobility(EComponentMobility::Movable);
		Air->SourceType = SLS_SpecifiedCubemap;
		Air->Cubemap = Soft;
		Air->Intensity = bNew ? 1.5f : 2.6f;
		FString Tint;
		Air->LightColor = Laid->TryGetStringField(TEXT("air"), Tint) ? FColor::FromHex(Tint) : FColor(255, 214, 176);
		// The room is closed, so some of the light is let through everywhere.
		Air->bLowerHemisphereIsBlack = false;
		Air->OcclusionTint = FColor(70, 50, 40);
		Air->RegisterComponent();
	}
	AshenGrade::Add(this, AshenGrade::EMood::Indoors);

	FActorSpawnParameters How;
	How.Owner = this;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const TArray<TSharedPtr<FJsonValue>>& Folk = One->GetArrayField(TEXT("folk"));
	for (int32 Index = 0; Index < Folk.Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> Who = Folk[Index]->AsObject();
		const bool bKeeper = Index == Folk.Num() - 1;
		TArray<TSharedPtr<FJsonValue>> Stands;
		if (bNew)
		{
			const TArray<TSharedPtr<FJsonValue>>& Spots = Laid->GetArrayField(TEXT("folk"));
			if (!bKeeper && !Spots.IsValidIndex(Index))
			{
				continue;
			}
			Stands = bKeeper ? Laid->GetArrayField(TEXT("keeper")) : Spots[Index]->AsArray();
		}
		TArray<FString> Parts;
		Who->TryGetStringArrayField(TEXT("parts"), Parts);
		const FVector At = bNew ? Place(ShopCell(Stands, 0), ShopCell(Stands, 1), ShopCell(Stands, 2)) : Place(Who->GetNumberField(TEXT("x")), Who->GetNumberField(TEXT("z")), Who->GetNumberField(TEXT("y")));
		if (AAshenVillager* Person = GetWorld()->SpawnActor<AAshenVillager>(GetActorLocation() + At, FRotator(0.f, bNew ? ShopCell(Stands, 3) : Who->GetNumberField(TEXT("yaw")), 0.f), How))
		{
			FAshenPalette Look(Who->GetStringField(TEXT("cl")), Who->GetStringField(TEXT("cl2")), Who->GetStringField(TEXT("hair")));
			float Tall = 1.f, Broad = 1.f;
			int32 Skin = 2;
			Who->TryGetNumberField(TEXT("scale"), Tall);
			Who->TryGetNumberField(TEXT("broad"), Broad);
			Who->TryGetNumberField(TEXT("skin"), Skin);
			Look.Skinned(Skin);
			Person->Settle(Parts, Look, Tall,
				TArray<FVector>(), 0.f, Who->GetNumberField(TEXT("talk")) > 0.0, Who->GetStringField(TEXT("name")), Broad, Skin + Parts.Num());
			if (Who->GetNumberField(TEXT("still")) > 0.0)
			{
				Person->HoldStill();
			}
			People.Add(Person);
			// The keeper comes last.
			Counter = At;
		}
	}
	UAshenGame* Game = UAshenGame::Get(this);
	const TArray<TSharedPtr<FJsonValue>>& Beasts = One->GetArrayField(TEXT("beasts"));
	for (int32 Index = 0; Index < Beasts.Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> Beast = Beasts[Index]->AsObject();
		TArray<TSharedPtr<FJsonValue>> Lies;
		if (bNew)
		{
			const TArray<TSharedPtr<FJsonValue>>& Spots = Laid->GetArrayField(TEXT("beasts"));
			if (!Spots.IsValidIndex(Index))
			{
				continue;
			}
			Lies = Spots[Index]->AsArray();
		}
		const FString Kind = Beast->GetStringField(TEXT("kind"));
		// Only a Necromancer has an Abomination to leave on the slab.
		if (Kind == TEXT("abom") && (!Game || Game->Hero().HeroClass != TEXT("Necromancer")))
		{
			continue;
		}
		const FVector At = bNew ? Place(ShopCell(Lies, 0), ShopCell(Lies, 1), 0.5) : Place(Beast->GetNumberField(TEXT("x")), Beast->GetNumberField(TEXT("z")), 0.5);
		if (AAshenVillager* Animal = GetWorld()->SpawnActor<AAshenVillager>(GetActorLocation() + At, FRotator(0.f, bNew ? ShopCell(Lies, 2) : Beast->GetNumberField(TEXT("yaw")), 0.f), How))
		{
			Animal->SettleBeast(Kind == TEXT("abom") ? TEXT("abom2") : *Kind, Kind == TEXT("abom") ? 1.5f : 1.f);
			People.Insert(Animal, 0);
		}
	}
	return true;
}

FTransform AAshenShop::Entry(float HalfHeight) const
{
	return FTransform(FRotator::ZeroRotator, GetActorLocation() + Place(Wide / 2.0, Deep - (bNew ? 38.0 : 168.0), 1.0) + FVector(0.f, 0.f, HalfHeight + 6.f));
}

bool AAshenShop::AtCounter(const FVector& Location) const
{
	const FVector Here = Location - GetActorLocation();
	if (bNew)
	{
		return FVector::Dist2D(Here, Counter) < 330.0;
	}
	// Some sit back behind a table and are spoken to across it.
	return FMath::Abs(Here.Y - Counter.Y) < 620.0 && FMath::Abs(Here.X - Counter.X) < (Business > 0 ? 640.0 : 900.0);
}

bool AAshenShop::AtDoor(const FVector& Location) const
{
	return FVector::Dist2D(Location, GetActorLocation() + Place(Wide / 2.0, Deep, 0.0)) < (bNew ? 150.0 : 260.0);
}

bool AAshenShop::PastDoor(const FVector& Location) const
{
	return Location.X < (GetActorLocation() + Place(0.0, Deep - 4.0, 0.0)).X;
}

void AAshenShop::Greet()
{
	if (People.Num() > 0 && IsValid(People.Last()))
	{
		People.Last()->Greet();
	}
}

void AAshenShop::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	UntilShade -= DeltaSeconds;
	if (UntilShade <= 0.f)
	{
		UntilShade = 0.6f;
		if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			AshenGrade::Shade(Lamps, Player->GetActorLocation(), 4);
		}
	}
	// Flames are never quite still.
	for (int32 Index = 0; Index < Lamps.Num(); ++Index)
	{
		if (IsValid(Lamps[Index]))
		{
			const float Seed = Index * 2.3f;
			Lamps[Index]->SetIntensity(Glow[Index] * (0.93f + 0.05f * FMath::Sin(Time * 9.f + Seed) + 0.04f * FMath::Sin(Time * 13.7f + Seed * 1.9f)));
		}
	}
}

void AAshenShop::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (AAshenVillager* Person : People)
	{
		if (IsValid(Person))
		{
			Person->Destroy();
		}
	}
	People.Reset();
	Super::EndPlay(EndPlayReason);
}
