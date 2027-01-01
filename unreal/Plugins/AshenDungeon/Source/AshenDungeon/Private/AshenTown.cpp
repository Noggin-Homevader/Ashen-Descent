#include "AshenTown.h"
#include "AshenChart.h"

#include "AshenRelics.h"
#include "AshenWild.h"

#include "AshenCourt.h"
#include "AshenData.h"
#include "AshenRaid.h"
#include "AshenDyes.h"
#include "AshenGrade.h"
#include "AshenSave.h"
#include "AshenShop.h"
#include "AshenVillager.h"
#include "AshenVoice.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	/** The middle of the gazebo, in the plan's units. */
	constexpr double ShrineX = 2215.0, ShrineZ = 890.0;
	/** The middle of the frame the market is laid out in: the square south-east of the fountain. */
	constexpr double MarketX = 2649.0, MarketZ = 1401.0;
	/** And of the artisans' yards, east of the gate. */
	constexpr double CourtX = 2640.0, CourtZ = 225.0;
	/** The town as Ashen Descent lays it out: 3400 of its units across and 3000 deep, the gate to the north (+X here). */
	struct FPlanTown
	{
		struct FTree { FVector At; float Size = 1.f; float Turn = 0.f; FString Kind; };
		struct FLamp { FVector At; float Glow = 0.f; FLinearColor Colour; };
		struct FFolk
		{
			FVector At; float Yaw = 0.f; TArray<FString> Parts; FString Cloth, Second, Hair, Name; TArray<FVector> Round; float Pace = 0.f; float Stature = 1.f; bool bTalks = false; float Broad = 1.f; int32 Skin = 2; bool bStall = false;
		};
		TArray<FTree> Trees;
		TArray<FLamp> Lamps;
		TArray<FFolk> Folk;
		TArray<FBox2D> Blocks;
		/** What is underfoot, twenty units to a letter. */
		TArray<FString> Feet;
		TArray<FVector> Stations, Seconds;
		FVector Start = FVector::ZeroVector;
		float Scale = 4.4668f;
		bool bRead = false;

		FVector Place(double X, double Z, double Up) const
		{
			return FVector((1500.0 - Z) * Scale, (X - 1700.0) * Scale, Up * Scale);
		}
	};

	/** Which of the six stands now. */
	int32 TownNow = 0;

	const FPlanTown& Plan()
	{
		static FPlanTown Plans[AAshenTown::Towns];
		FPlanTown& Town = Plans[TownNow % AAshenTown::Towns];
		if (Town.bRead)
		{
			return Town;
		}
		Town.bRead = true;
		FString Text;
		TSharedPtr<FJsonObject> Root;
		const FString Path = FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Town") / (TownNow % AAshenTown::Towns ? FString::Printf(TEXT("town%d.json"), TownNow % AAshenTown::Towns) : FString(TEXT("hollow.json")));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("Ashen: the town's plan cannot be read from %s"), *Path);
			return Town;
		}
		Town.Scale = Root->GetNumberField(TEXT("scale"));
		auto Number = [](const TArray<TSharedPtr<FJsonValue>>& Row, int32 Index) { return Row.IsValidIndex(Index) ? Row[Index]->AsNumber() : 0.0; };
		auto Spot = [Number, &Town](const TArray<TSharedPtr<FJsonValue>>& Row) { return Town.Place(Number(Row, 0), Number(Row, 1), Number(Row, 2)); };
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("trees")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
			Town.Trees.Add({ Town.Place(Number(Row, 0), Number(Row, 2), Number(Row, 1)), float(Number(Row, 3)), float(FMath::RadiansToDegrees(Number(Row, 4))), Row[5]->AsString() });
		}
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("lamps")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
			Town.Lamps.Add({ Town.Place(Number(Row, 0), Number(Row, 2), Number(Row, 1)), float(Number(Row, 3)),
				FLinearColor(FMath::Pow(Number(Row, 4), 2.2), FMath::Pow(Number(Row, 5), 2.2), FMath::Pow(Number(Row, 6), 2.2)) });
		}
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("blocks")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
			Town.Blocks.Add(FBox2D(FVector2D(Number(Row, 0), Number(Row, 1)), FVector2D(Number(Row, 2), Number(Row, 3))));
		}
		Root->TryGetStringArrayField(TEXT("feet"), Town.Feet);
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("stations")))
		{
			Town.Stations.Add(Spot(Each->AsArray()));
		}
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("second")))
		{
			Town.Seconds.Add(Spot(Each->AsArray()));
		}
		Town.Start = Spot(Root->GetArrayField(TEXT("start")));
		for (const TSharedPtr<FJsonValue>& Each : Root->GetArrayField(TEXT("folk")))
		{
			const TSharedPtr<FJsonObject> Who = Each->AsObject();
			FPlanTown::FFolk& One = Town.Folk.AddDefaulted_GetRef();
			One.At = Town.Place(Who->GetNumberField(TEXT("x")), Who->GetNumberField(TEXT("z")), Who->GetNumberField(TEXT("y")));
			One.Yaw = Who->GetNumberField(TEXT("yaw"));
			Who->TryGetStringArrayField(TEXT("parts"), One.Parts);
			One.Cloth = Who->GetStringField(TEXT("cl"));
			One.Second = Who->GetStringField(TEXT("cl2"));
			One.Hair = Who->GetStringField(TEXT("hair"));
			One.Name = Who->GetStringField(TEXT("name"));
			One.Pace = Who->GetNumberField(TEXT("speed"));
			One.Stature = Who->GetNumberField(TEXT("scale"));
			One.bTalks = Who->GetNumberField(TEXT("talk")) > 0.0;
			Who->TryGetNumberField(TEXT("broad"), One.Broad);
			Who->TryGetNumberField(TEXT("skin"), One.Skin);
			One.bStall = Who->HasField(TEXT("stall"));
			for (const TSharedPtr<FJsonValue>& Step : Who->GetArrayField(TEXT("route")))
			{
				One.Round.Add(Spot(Step->AsArray()));
			}
		}
		return Town;
	}

	constexpr float Reach = 330.f;
	/** How far out the fountain's step goes, and its basin. */
	constexpr double FountainStep = 455.0, FountainRim = 372.0;

	/** What each town's portal and crystal are made of and lit by. */
	struct FTownRelics { const TCHAR* Stone; const TCHAR* Gate; const TCHAR* Deep; const TCHAR* Crystal; float Moss; };
	const FTownRelics& RelicsOf(int32 Town)
	{
		static const FTownRelics All[] = {
			{ TEXT("FFF4E4"), TEXT("FF7A2A"), TEXT("5A1204"), TEXT("6AC8FF"), 0.5f }, { TEXT("D4E8FF"), TEXT("7ADCFF"), TEXT("0A2A5A"), TEXT("9FE6FF"), 0.f }, { TEXT("A08A82"), TEXT("FF4A10"), TEXT("4A0800"), TEXT("FFA83A"), 0.f },
			{ TEXT("D0E0C0"), TEXT("4AFFB8"), TEXT("04402A"), TEXT("B070FF"), 1.f }, { TEXT("C8E4E0"), TEXT("3AC8FF"), TEXT("02283A"), TEXT("5AFFE0"), 0.7f }, { TEXT("FFFFFF"), TEXT("C890FF"), TEXT("180A4A"), TEXT("FFE08A"), 0.f } };
		return All[FMath::Max(Town, 0) % UE_ARRAY_COUNT(All)];
	}
	/** The sky, the light and what the wind carries over each. */
	struct FTownAir
	{
		const TCHAR* Top; const TCHAR* Mid; const TCHAR* Fog; const TCHAR* Far; const TCHAR* Glow; const TCHAR* Sun;
		float SunPower, AirPower, FogThick, Cloud, Saw, Stars;
		/** The motes: their colour, how brightly they shine, how many, how big, and the way they go. */
		const TCHAR* Mote; float Shine; int32 Many; float Size; FVector Wind;
	};
	const FTownAir& AirOf(int32 Town)
	{
		static const FTownAir All[] = {
			{ TEXT("0E1020"), TEXT("6A4038"), TEXT("2A1E18"), TEXT("1A1410"), TEXT("B07050"), TEXT("FFB280"), 9.f, 4.4f, 0.012f, 0.5f, 0.f, 1.f, TEXT("FFC890"), 0.5f, 40, 0.012f, FVector(8.0, 4.0, 3.0) },
			{ TEXT("0E1430"), TEXT("404F78"), TEXT("1F2B3E"), TEXT("141C29"), TEXT("788198"), TEXT("A8C4FF"), 5.5f, 5.6f, 0.016f, 0.62f, 3.f, 1.f, TEXT("F4FAFF"), 0.45f, 360, 0.028f, FVector(45.0, 22.0, -95.0) },
			{ TEXT("1A0A12"), TEXT("66301E"), TEXT("3A1A0E"), TEXT("240E08"), TEXT("C05A28"), TEXT("FF9A60"), 8.f, 6.2f, 0.014f, 0.7f, 2.f, 0.3f, TEXT("FF6A1C"), 13.f, 150, 0.020f, FVector(16.0, 8.0, 58.0) },
			{ TEXT("0A1C1E"), TEXT("2C5444"), TEXT("14301F"), TEXT("0E2216"), TEXT("6AA080"), TEXT("C0FFD0"), 5.f, 6.f, 0.024f, 0.55f, 1.f, 0.7f, TEXT("8AFFC0"), 7.f, 130, 0.026f, FVector(5.0, 4.0, 7.0) },
			{ TEXT("0A1A2C"), TEXT("2A6478"), TEXT("123040"), TEXT("0C222C"), TEXT("70A8B0"), TEXT("A0E4FF"), 5.f, 5.2f, 0.017f, 0.5f, 0.f, 0.8f, TEXT("A8FFF0"), 2.4f, 90, 0.018f, FVector(30.0, 12.0, 5.0) },
			{ TEXT("0C0A2C"), TEXT("3C3478"), TEXT("1C1A3C"), TEXT("14122A"), TEXT("9890D0"), TEXT("D8CCFF"), 6.5f, 5.4f, 0.010f, 0.22f, 0.f, 2.6f, TEXT("FFE9A0"), 9.f, 120, 0.018f, FVector(4.0, 3.0, -16.0) } };
		return All[FMath::Max(Town, 0) % UE_ARRAY_COUNT(All)];
	}
}

AAshenTown::AAshenTown()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FString AAshenTown::StationName(int32 Station)
{
	const TCHAR* Names[] = { TEXT("Merchant"), TEXT("Stash"), TEXT("Enter the portal"), TEXT("Save at the crystal"), TEXT("Kennel") };
	return Station >= 0 && Station < UE_ARRAY_COUNT(Names) ? Names[Station] : FString();
}

FVector AAshenTown::GetStationLocation(int32 Station) const
{
	return Plan().Stations.IsValidIndex(Station) ? GetActorLocation() + Plan().Stations[Station] : GetActorLocation();
}

int32 AAshenTown::StationAt(const FVector& Location) const
{
	for (int32 Station = 0; Station < Plan().Stations.Num(); ++Station)
	{
		// The merchant, the bank and the kennel are visited indoors now.
		if (Station != 2 && Station != 3)
		{
			continue;
		}
		// The gate is wide, and reached by its steps.
		if (Station == 3 ? Shrine && FVector::Dist2D(Location, Shrine->GetComponentLocation()) < 500.0 : FVector::Dist2D(Location, GetStationLocation(Station)) <= 620.f)
		{
			return Station;
		}
	}
	return INDEX_NONE;
}

bool AAshenTown::AtWarTable(const FVector& Location) const
{
	return bTableSet && !IsHidden() && FVector::Dist2D(Location, WarTable) < 340.0 && FMath::Abs(Location.Z - WarTable.Z) < 400.0;
}

FVector AAshenTown::BoardRight() const
{
	return FRotator(0.f, 90.f, 0.f).RotateVector(FVector(1.0, 0.0, 0.0));
}

FVector2D AAshenTown::OnBoard(const FVector& At) const
{
	const FVector Off = FRotator(0.f, 90.f, 0.f).UnrotateVector(At - WarTable);
	return FVector2D(Off.X, Off.Y);
}

void AAshenTown::PlaceEye(AActor* Eye, const FVector2D& Over, float High) const
{
	// Nearly straight down, tipped a little so that the beasts still stand up from the board.
	const FRotator Front(0.f, 90.f, 0.f);
	const FVector Look = WarTable + Front.RotateVector(FVector(Over.X, Over.Y, 100.0));
	const FVector From = Look + Front.RotateVector(FVector(0.0, -0.24 * High, High));
	Eye->SetActorLocationAndRotation(From, FRotationMatrix::MakeFromXZ(Look - From, Front.RotateVector(FVector(0.0, 1.0, 0.0))).Rotator());
}

void AAshenTown::ShowLettering(bool bShown)
{
	for (UTextRenderComponent* Each : Lettering)
	{
		if (Each)
		{
			Each->SetVisibility(bShown);
		}
	}
}

void AAshenTown::LiftPiece(FName Key, float DeltaSeconds)
{
	for (FBoardPiece& Each : Board)
	{
		if (Each.Beast)
		{
			Each.Up = FMath::FInterpTo(Each.Up, Each.Key == Key ? 1.f : 0.f, DeltaSeconds, 7.f);
			Each.Beast->SetWorldLocation(Each.Rest + FVector(0.0, 0.0, 9.0 * Each.Up));
			Each.Beast->SetWorldScale3D(FVector(Each.Size * (1.f + 0.14f * Each.Up)));
		}
	}
}

FName AAshenTown::Footing(const FVector& At) const
{
	const FVector Off = At - GetActorLocation();
	const int32 X = FMath::FloorToInt((Off.Y / Plan().Scale + 1700.0) / 20.0), Z = FMath::FloorToInt((1500.0 - Off.X / Plan().Scale) / 20.0);
	const TCHAR Sort = Plan().Feet.IsValidIndex(Z) && Plan().Feet[Z].IsValidIndex(X) ? Plan().Feet[Z][X] : TEXT('r');
	switch (Sort)
	{
	case TEXT('w'): return TEXT("wood");
	case TEXT('g'): return TEXT("grass");
	case TEXT('d'): return TEXT("dirt");
	case TEXT('s'): return TEXT("snow");
	case TEXT('n'): return TEXT("sand");
	default: return TEXT("stone");
	}
}

void AAshenTown::Ways()
{
	auto Craft = [this](const TCHAR* Name, const FVector& At, float Yaw, bool bSolid)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			return;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetStaticMesh(Mesh);
		Piece->SetupAttachment(RootComponent);
		Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Piece->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Piece->RegisterComponent();
		Piece->SetWorldLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
		Made.Add(Piece);
	};
	auto Floor = [this](double X, double Z)
	{
		const FVector At = GetActorLocation() + Plan().Place(X, Z, 0.0);
		FHitResult Ground;
		return GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.0, 0.0, 420.0), At - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic)) ? FVector(Ground.ImpactPoint) : At;
	};
	// The crystal's own square: open on its four sides, with somewhere to sit at the corners.
	auto Garden = [&](double X, double Z, double Seat, double Bed)
	{
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const double Angle = UE_DOUBLE_PI * (0.25 + 0.5 * Corner), C = FMath::Cos(Angle), S = FMath::Sin(Angle);
			const FVector Middle = Floor(X, Z), Bench = Floor(X + C * Seat, Z + S * Seat);
			Craft(TEXT("sq_bench"), Bench, (Middle - Bench).Rotation().Yaw - 90.f, true);
			if (Bed > 0.0)
			{
				Craft(TEXT("sq_planter"), Floor(X + C * Bed, Z + S * Bed), 40.f * Corner, true);
			}
		}
	};
	Garden(ShrineX, ShrineZ, 122.0, 152.0);
	// The terrace by the gate, where the crystal once stood.
	Craft(TEXT("sq_planter"), Floor(2155.0, 488.0), 0.f, true);
	Garden(2155.0, 488.0, 46.0, 0.0);

	// Posts at the crossings, with a board for each of the nearest places, pointing the way.
	struct FGoal { FString Name; FVector2D At; };
	TArray<FGoal> Goals = { { TEXT("Dungeon Gate"), FVector2D(1700.0, 180.0) }, { TEXT("Save Crystal"), FVector2D(ShrineX, ShrineZ) }, { TEXT("War Camp"), FVector2D(900.0, 232.0) }, { TEXT("Market"), FVector2D(2225.0, 1365.0) }, { TEXT("Artisans"), FVector2D(2860.0, 225.0) } };
	static const TMap<FName, const TCHAR*> Short = { { TEXT("smi"), TEXT("Smithy") }, { TEXT("arm"), TEXT("Armoury") }, { TEXT("sup"), TEXT("Apothecary") }, { TEXT("tra"), TEXT("Trading Post") }, { TEXT("gam"), TEXT("Den of Embers") }, { TEXT("gld"), TEXT("Guildhall") },
		{ TEXT("charnel"), TEXT("Charnel House") }, { TEXT("kennel"), TEXT("Beast Pen") }, { TEXT("tav"), TEXT("Tavern") }, { TEXT("arc"), TEXT("Arcanum") }, { TEXT("vault"), TEXT("Vault") } };
	for (const AAshenShop::FDoor& Door : AAshenShop::Doors())
	{
		if (const TCHAR* const* Name = Short.Find(Door.Id))
		{
			Goals.Add({ *Name, FVector2D(Door.At.Y / Plan().Scale + 1700.0, 1500.0 - Door.At.X / Plan().Scale) });
		}
	}
	for (const FVector2D& Post : { FVector2D(1816.0, 842.0), FVector2D(1816.0, 1476.0), FVector2D(972.0, 1056.0), FVector2D(2428.0, 1056.0), FVector2D(1812.0, 2268.0) })
	{
		const FVector Foot = Floor(Post.X, Post.Y);
		Craft(TEXT("sign_post"), Foot, 45.f, true);
		TArray<FGoal> Near = Goals;
		Near.Sort([&Post](const FGoal& A, const FGoal& B) { return FVector2D::DistSquared(A.At, Post) < FVector2D::DistSquared(B.At, Post); });
		// The gate and the crystal are on every one of them.
		TArray<FGoal> Shown = { Goals[0], Goals[1] };
		for (const FGoal& Each : Near)
		{
			if (Shown.Num() < 7 && Each.Name != Goals[0].Name && Each.Name != Goals[1].Name)
			{
				Shown.Add(Each);
			}
		}
		for (int32 Index = 0; Index < Shown.Num(); ++Index)
		{
			const FVector Way((Post.Y - Shown[Index].At.Y), Shown[Index].At.X - Post.X, 0.0);
			const FVector Along = Way.GetSafeNormal2D(), Tail = Foot + FVector(0.0, 0.0, 302.0 - Index * 27.0);
			Craft(TEXT("sign_plank"), Tail, Along.Rotation().Yaw, false);
			for (const double Face : { -1.0, 1.0 })
			{
				const FVector Out = FVector(-Along.Y, Along.X, 0.0) * Face;
				UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this);
				Name->SetupAttachment(RootComponent);
				Name->RegisterComponent();
				Name->SetWorldLocationAndRotation(Tail + Along * 66.0 + Out * 3.7, Out.Rotation());
				Name->SetText(FText::FromString(Shown[Index].Name));
				Name->SetHorizontalAlignment(EHTA_Center);
				Name->SetVerticalAlignment(EVRTA_TextCenter);
				Name->SetWorldSize(16.f);
				Name->SetTextRenderColor(Index < 2 ? FColor(255, 214, 120) : FColor(250, 240, 215));
				Made.Add(Name);
			}
		}
	}
}

void AAshenTown::SetWarTable()
{
	// A commander's camp west of the gate: a pavilion, and in it a round table with the continent of Caldrath on it.
	bTableSet = true;
	const FVector Middle = GetActorLocation() + Plan().Place(900.0, 232.0, 0.0);
	auto Floor = [this](const FVector& At) -> FVector
	{
		FHitResult Ground;
		return GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.0, 0.0, 500.0), At - FVector(0.0, 0.0, 600.0), FCollisionObjectQueryParams(ECC_WorldStatic)) ? FVector(Ground.ImpactPoint) : At;
	};
	WarTable = Floor(Middle);
	// The way in looks back over the town.
	const FRotator Front(0.f, 90.f, 0.f);
	auto Put = [this](UStaticMesh* Mesh, const FVector& At, const FRotator& Turn, float Size, bool bSolid, const FLinearColor* Light = nullptr) -> UStaticMeshComponent*
	{
		if (!Mesh)
		{
			return nullptr;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetStaticMesh(Mesh);
		Piece->SetupAttachment(RootComponent);
		Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Piece->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Piece->RegisterComponent();
		Piece->SetWorldLocationAndRotation(At, Turn);
		Piece->SetWorldScale3D(FVector(Size));
		if (Light)
		{
			if (UMaterialInstanceDynamic* Own = Piece->CreateDynamicMaterialInstance(0))
			{
				Own->SetVectorParameterValue(TEXT("Rune"), *Light / FMath::Max(Light->GetMax(), 0.05f));
				Own->SetScalarParameterValue(TEXT("Power"), 5.f);
			}
		}
		Made.Add(Piece);
		return Piece;
	};
	auto Craft = [](const TCHAR* Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	auto Beside = [&](double Ahead, double Right) { return Floor(Middle + Front.RotateVector(FVector(Right, Ahead, 0.0))); };
	if (UStaticMeshComponent* Tent = Put(Craft(TEXT("camp_tent")), WarTable, Front, 1.f, true))
	{
		// One thickness of cloth: it must stop the light from either side, or the roof comes out in patches.
		Tent->bCastShadowAsTwoSided = true;
		Tent->MarkRenderStateDirty();
	}
	Put(Craft(TEXT("camp_table")), WarTable, Front, 1.f, true);
	// A piece on the board for each of the four, where it lives.
	struct FPiece { const TCHAR* Key; const TCHAR* Model; FVector At; float Size, Turn; };
	static const FPiece Pieces[] = { { TEXT("skarn"), TEXT("skarn"), FVector(-50.0, 8.0, 100.6), 0.17f, 200.f }, { TEXT("ash"), TEXT("ashk"), FVector(62.0, -40.0, 99.6), 0.11f, 150.f }, { TEXT("vhool"), TEXT("vhool"), FVector(-60.0, -55.0, 98.7), 0.12f, 200.f }, { TEXT("hrim"), TEXT("hrim"), FVector(2.0, 72.0, 121.2), 0.105f, 180.f } };
	for (const FPiece& Each : Pieces)
	{
		const FAshenRaidDef* Def = FAshenRaidDef::Of(Each.Key);
		const FLinearColor Light = Def ? FLinearColor(FColor::FromHex(Def->Colour)) : FLinearColor::White;
		const FVector At = WarTable + Front.RotateVector(Each.At - FVector(0.0, 0.0, 3.0));
		Put(Craft(TEXT("camp_piece")), At, Front, 1.f, false, &Light);
		UStaticMesh* Beast = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Monsters/%s/%s/StaticMeshes/%s.%s"), Each.Model, Each.Model, Each.Model, Each.Model), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (UStaticMeshComponent* Stands = Put(Beast, At + FVector(0.0, 0.0, 4.6), FRotator(0.f, Front.Yaw + Each.Turn, 0.f), Each.Size, false))
		{
			Stands->SetMobility(EComponentMobility::Movable);
			Board.Add({ Each.Key, At + FVector(0.0, 0.0, 8.0), Stands, Stands->GetComponentLocation(), Each.Size });
		}
	}
	// Names on the board, to be read from where one stands.
	auto Write = [&](const TCHAR* Text, const FVector& At, float Size, const FColor& Colour)
	{
		UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this);
		Name->SetupAttachment(RootComponent);
		Name->RegisterComponent();
		Name->SetWorldLocationAndRotation(WarTable + Front.RotateVector(At), FRotationMatrix::MakeFromXZ(FVector::UpVector, Front.RotateVector(FVector(0.0, 1.0, 0.0))).Rotator());
		Name->SetText(FText::FromString(Text));
		Name->SetHorizontalAlignment(EHTA_Center);
		Name->SetVerticalAlignment(EVRTA_TextCenter);
		Name->SetWorldSize(Size);
		Name->SetTextRenderColor(Colour);
		Lettering.Add(Name);
		Made.Add(Name);
	};
	Write(TEXT("CALDRATH"), FVector(62.0, -128.0, 97.4), 15.f, FColor(255, 232, 180));
	Write(TEXT("The Broken Moor"), FVector(-50.0, -14.0, 105.0), 6.5f, FColor(40, 26, 12));
	Write(TEXT("The Red Dunes"), FVector(62.0, -62.0, 104.0), 6.5f, FColor(60, 24, 8));
	Write(TEXT("The Drowned Mire"), FVector(-60.0, -77.0, 103.0), 6.5f, FColor(230, 240, 200));
	Write(TEXT("The Frozen Reach"), FVector(2.0, 48.0, 124.0), 6.5f, FColor(20, 40, 70));
	Write(TEXT("The Sundered Sea"), FVector(-88.0, 118.0, 97.4), 7.f, FColor(170, 205, 240));
	static const FVector Towns_[] = { FVector(12, 5, 0), FVector(-32, 66, 0), FVector(36, -72, 0), FVector(-30, -80, 0), FVector(98, 8, 0), FVector(52, 42, 0) };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Towns_); ++Index)
	{
		Write(*NameOf(Index), Towns_[Index] + FVector(0.0, -9.0, 116.0), 4.2f, Index == TownNow ? FColor(255, 210, 90) : FColor(245, 240, 225));
		Board.Add({ FName(*FString::Printf(TEXT("T%d"), Index)), WarTable + Front.RotateVector(Towns_[Index] + FVector(0.0, 0.0, 104.0)), nullptr, FVector::ZeroVector, 1.f });
	}
	// The rest of the camp.
	for (const double Side : { -1.0, 1.0 })
	{
		Put(Craft(TEXT("camp_brazier")), Beside(620.0, Side * 260.0), Front, 1.f, true);
		Put(Craft(TEXT("camp_banner")), Beside(640.0, Side * 400.0), Front, 1.f, true);
		Put(Craft(TEXT("camp_stool")), Beside(-60.0, Side * 262.0), Front, 1.f, false);
		Put(Craft(TEXT("camp_stakes")), Beside(330.0, Side * 830.0), FRotator(0.f, Front.Yaw - Side * 62.f, 0.f), 1.f, true);
		Put(Craft(TEXT("camp_stakes")), Beside(90.0, Side * 880.0), FRotator(0.f, Front.Yaw - Side * 84.f, 0.f), 1.f, true);
	}
	Put(Craft(TEXT("camp_rack")), Beside(-60.0, -430.0), FRotator(0.f, Front.Yaw - 90.f, 0.f), 1.f, true);
	Put(Craft(TEXT("camp_chest")), Beside(-330.0, -230.0), FRotator(0.f, Front.Yaw + 14.f, 0.f), 1.f, true);
	Put(Craft(TEXT("camp_chest")), Beside(-340.0, 220.0), FRotator(0.f, Front.Yaw - 20.f, 0.f), 0.9f, true);
	Put(Craft(TEXT("camp_rack")), Beside(-60.0, 430.0), FRotator(0.f, Front.Yaw + 90.f, 0.f), 1.f, true);
	auto Lamp = [this](const FVector& At, float Strength, float Far, const FLinearColor& Colour)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = Far;
		Light->LightColor = Colour.ToFColor(true);
		Light->SourceRadius = 14.f;
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetWorldLocation(At);
		Made.Add(Light);
		Lamps.Add(Light);
	};
	Lamp(WarTable + FVector(0.0, 0.0, 330.0), 40.f, 1100.f, FLinearColor(1.f, 0.72f, 0.42f));
	for (const double Side : { -1.0, 1.0 })
	{
		Lamp(Beside(620.0, Side * 260.0) + FVector(0.0, 0.0, 150.0), 34.f, 900.f, FLinearColor(1.f, 0.46f, 0.14f));
	}
	// What burns and what runs is heard before it is seen.
	for (const double Side : { -1.0, 1.0 })
	{
		AshenVoice::Loop(RootComponent, TEXT("loop_fire"), Beside(620.0, Side * 260.0) + FVector(0.0, 0.0, 110.0), 0.55f, 1100.f);
	}
	AshenVoice::Loop(RootComponent, TEXT("loop_fountain"), GetActorLocation() + Plan().Place(1700.0, 1150.0, 30.0), 0.6f, 1900.f);
	AshenVoice::Loop(RootComponent, TEXT("loop_portal"), GetActorLocation() + Plan().Place(1700.0, 118.0, 90.0), 0.55f, 2000.f);
	for (const AAshenShop::FDoor& Door : AAshenShop::Doors())
	{
		if (Door.Id == TEXT("smi"))
		{
			AshenVoice::Loop(RootComponent, TEXT("loop_forge"), GetActorLocation() + Door.At + FVector(0.0, 0.0, 120.0), 0.6f, 1300.f);
		}
	}
	// And the artisans, east of the gate.
	Ways();
	Court = GetWorld()->SpawnActor<AAshenCourt>(GetActorLocation() + Plan().Place(CourtX, CourtZ, 0.0), FRotator::ZeroRotator);
	if (Court)
	{
		Court->Lay(TownNow, FTransform(FRotator::ZeroRotator, GetActorLocation() + Plan().Place(CourtX, CourtZ, 0.0)), FTransform(FRotator::ZeroRotator, GetActorLocation() + Plan().Place(MarketX, MarketZ, 0.0)));
		Lamps.Append(Court->Lamps);
	}
	// Two or three places along the canal and off the quay where the water stirs.
	const FVector Here = GetActorLocation();
	auto Water = [&](double X0, double Z0, double X1, double Z1, double Up)
	{
		FBox Body(ForceInit);
		Body += Here + Plan().Place(X0, Z0, Up);
		Body += Here + Plan().Place(X1, Z1, Up - 60.0);
		AshenWaters::Know(GetWorld(), Body);
	};
	Water(4.0, 2350.0, 3396.0, 2450.0, 80.2);
	Water(4.0, 3326.0, 3396.0, 3900.0, 63.0);
	AAshenFishSpot::Scatter(GetWorld(), Here + Plan().Place(1000.0, 2400.0, 82.0), 3400.f, 1);
	AAshenFishSpot::Scatter(GetWorld(), Here + Plan().Place(2400.0, 2400.0, 82.0), 3400.f, 1);
	AAshenFishSpot::Scatter(GetWorld(), Here + Plan().Place(1100.0, 3345.0, 70.0), 2600.f, 1);
	AAshenFishSpot::Scatter(GetWorld(), Here + Plan().Place(2500.0, 3345.0, 70.0), 2600.f, 1);
}

FName AAshenTown::DoorAt(const FVector& Location) const
{
	FName Found;
	double Nearest = Reach;
	for (const AAshenShop::FDoor& Door : AAshenShop::Doors())
	{
		const double Apart = FVector::Dist2D(Location, GetActorLocation() + Door.At);
		if (Apart <= Nearest)
		{
			Nearest = Apart;
			Found = Door.Id;
		}
	}
	return Found;
}

FTransform AAshenTown::Doorstep(FName Shop, float HalfHeight) const
{
	for (const AAshenShop::FDoor& Door : AAshenShop::Doors())
	{
		if (Door.Id == Shop)
		{
			const FRotator Street(0.f, Door.StreetYaw, 0.f);
			FVector At = GetActorLocation() + Door.At + Street.Vector() * 190.f;
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.f, 0.f, 260.f), At - FVector(0.f, 0.f, 400.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				At = Ground.ImpactPoint;
			}
			return FTransform(Street, At + FVector(0.f, 0.f, HalfHeight + 8.f));
		}
	}
	return Arrival(HalfHeight);
}

void AAshenTown::SetIndoors(bool bIndoors)
{
	if (IsValid(Court))
	{
		Court->Hide(bIndoors);
	}
	SetActorHiddenInGame(bIndoors);
	for (USceneComponent* Light : Heaven)
	{
		if (IsValid(Light))
		{
			Light->SetVisibility(!bIndoors);
		}
	}
	for (UPointLightComponent* Lamp : Lamps)
	{
		if (IsValid(Lamp))
		{
			Lamp->SetVisibility(!bIndoors);
		}
	}
	for (TActorIterator<AAshenVillager> Each(GetWorld()); Each; ++Each)
	{
		if (Each->GetOwner() == this)
		{
			Each->SetActorHiddenInGame(bIndoors);
		}
	}
}

FTransform AAshenTown::Arrival(float HalfHeight) const
{
	return FTransform(FRotator::ZeroRotator, GetActorLocation() + Plan().Start + FVector(0.f, 0.f, HalfHeight + 12.f));
}

void AAshenTown::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build(FMath::Max(PreviewTown, 0));
}

UStaticMeshComponent* AAshenTown::Model(const TCHAR* Name, bool bSolid)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Town/%s/%s/StaticMeshes/%s.%s"), Name, Name, Name, Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Piece->SetStaticMesh(Mesh);
	Piece->SetupAttachment(RootComponent);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Piece->RegisterComponent();
	if (TownNow != 3)
	{
		// People live here: the stones are scrubbed. Only Mirefen, in its bog, cannot keep the moss off.
		if (!Bare)
		{
			UMaterialInterface* Paint = Piece->GetMaterial(0);
			Bare = Paint && Paint->GetName() == TEXT("M_Town") ? UMaterialInstanceDynamic::Create(Paint, this) : nullptr;
			if (Bare)
			{
				Bare->SetScalarParameterValue(TEXT("Mossy"), 0.f);
			}
		}
		if (Bare && Piece->GetMaterial(0) == Bare->Parent)
		{
			Piece->SetMaterial(0, Bare);
		}
	}
	Made.Add(Piece);
	return Piece;
}

void AAshenTown::Build(int32 Town)
{
	for (USceneComponent* Part : Made)
	{
		if (IsValid(Part))
		{
			Part->DestroyComponent();
		}
	}
	// Playing copies the town already standing in the editor: that copy has to go too, or everything is there twice.
	TInlineComponentArray<UActorComponent*> Standing(this);
	for (UActorComponent* Part : Standing)
	{
		if (IsValid(Part) && Part != RootComponent && Part->CreationMethod == EComponentCreationMethod::UserConstructionScript)
		{
			Part->DestroyComponent();
		}
	}
	Made.Reset();
	Lamps.Reset();
	Heaven.Reset();
	Fountain = nullptr;
	Built = Town;
	TownNow = Town % Towns;
	const FString Of = TownNow ? FString::Printf(TEXT("t%d_"), TownNow) : FString();
	const FTownAir& Weathers = AirOf(TownNow);

	for (int32 Across = 0; Across < 5; ++Across)
	{
		for (int32 Along = 0; Along < 6; ++Along)
		{
			Model(*(Of + FString::Printf(TEXT("solid_%d%d"), Across, Along)), true);
		}
	}
	// Ashen Descent's own war table ("yard") gives way to the camp.
	Model(*(Of + TEXT("fountain_still")), false);
	for (const TCHAR* Name : { TEXT("town_soft"), TEXT("town_far"), TEXT("fountain_moving") })
	{
		if (UStaticMeshComponent* Piece = Model(*(Of + Name), false))
		{
			// Flames and glows cast no shadow.
			Piece->SetCastShadow(!FString(Name).EndsWith(TEXT("_moving")));
		}
	}
	Fountain = UAshenFountain::Raise(this, GetActorLocation() + Plan().Place(1700.0, 1150.0, 0.0));
	Made.Add(Fountain);
	{
		// Its rim and its steps are laid too finely to walk on: a broad low step goes all the way round it instead, and the
		// basin above that is one solid round. Nobody is caught between the two.
		const FVector Heart = GetActorLocation() + Plan().Place(1700.0, 1150.0, 0.0);
		auto Round = [&](double Across, double Low, double Up)
		{
			for (int32 Side = 0; Side < 8; ++Side)
			{
				UBoxComponent* Box = NewObject<UBoxComponent>(this);
				Box->CreationMethod = EComponentCreationMethod::UserConstructionScript;
				Box->SetupAttachment(RootComponent);
				// Four boxes laid across one another at each eighth of a turn make a sixteen-sided drum.
				Box->SetBoxExtent(FVector(Across * 0.98, Across * FMath::Tan(UE_DOUBLE_PI / 16.0), (Up - Low) / 2.0));
				Box->SetCollisionProfileName(TEXT("BlockAll"));
				Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
				Box->SetCollisionObjectType(ECC_WorldStatic);
				Box->RegisterComponent();
				Box->SetWorldLocationAndRotation(Heart + FVector(0.0, 0.0, (Up + Low) / 2.0), FRotator(0.0, Side * 22.5, 0.0));
				Made.Add(Box);
			}
		};
		Round(FountainStep, -40.0, 12.0);
		Round(FountainRim, -40.0, 260.0);
	}

	// The portal under the temple's roof, and the save crystal in its gazebo.
	{
		const FTownRelics& Mine = RelicsOf(Town);
		FAshenRelicLook Look;
		Look.Stone = FLinearColor(FColor::FromHex(Mine.Stone));
		Look.Light = FLinearColor(FColor::FromHex(Mine.Gate));
		Look.Deep = FLinearColor(FColor::FromHex(Mine.Deep));
		Look.Moss = Mine.Moss;
		Made.Add(UAshenPortal::Raise(this, FTransform(FQuat::Identity, GetActorLocation() + Plan().Place(1700.0, 118.0, 61.5), FVector(0.8f)), Look, true));
		Look.Light = FLinearColor(FColor::FromHex(Mine.Crystal));
		Shrine = UAshenShrine::Raise(this, FTransform(FRotator(0.f, 22.5f, 0.f), GetActorLocation() + Plan().Place(ShrineX, ShrineZ, 0.0), FVector(0.95f)), Look);
		Made.Add(Shrine);
	}

	// The trees, each kind drawn together.
	TMap<FString, UInstancedStaticMeshComponent*> Kinds;
	TMap<FString, TArray<FTransform>> Groves;
	for (const FPlanTown::FTree& Tree : Plan().Trees)
	{
		Groves.FindOrAdd(Tree.Kind).Add(FTransform(FRotator(0.f, Tree.Turn, 0.f), Tree.At, FVector(Tree.Size)));
	}
	TSet<FString> Planted;
	for (const TPair<FString, TArray<FTransform>>& Grove : Groves)
	{
		if (UInstancedStaticMeshComponent* Stand = AshenWild::TownTree(this, Grove.Key, Grove.Value))
		{
			Made.Add(Stand);
			Planted.Add(Grove.Key);
		}
	}
	for (const FPlanTown::FTree& Tree : Plan().Trees)
	{
		if (Planted.Contains(Tree.Kind))
		{
			continue;
		}
		UInstancedStaticMeshComponent*& Kind = Kinds.FindOrAdd(Tree.Kind);
		if (!Kind)
		{
			const FString Name = TEXT("tree_") + Tree.Kind;
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Town/%s/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name, *Name),
				nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Mesh)
			{
				continue;
			}
			Kind = NewObject<UInstancedStaticMeshComponent>(this);
			Kind->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Kind->SetStaticMesh(Mesh);
			Kind->SetupAttachment(RootComponent);
			Kind->SetMobility(EComponentMobility::Movable);
			Kind->SetCollisionProfileName(TEXT("NoCollision"));
			Kind->RegisterComponent();
			Made.Add(Kind);
		}
		Kind->AddInstance(FTransform(FRotator(0.f, Tree.Turn, 0.f), Tree.At, FVector(Tree.Size)));
	}

	// What grows of itself: grass on the lawns, tufts at the feet of walls and trees, reeds and lilies along the canal.
	{
		FString Text;
		TArray<TSharedPtr<FJsonValue>> Rows;
		// Grass comes up in the Hollow, and on the banks of Mirefen and Tidewreck; not in snow, on ash or between marble.
		if ((TownNow == 0 || TownNow == 3 || TownNow == 4) && FFileHelper::LoadFileToString(Text, *(FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Town/green.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Rows))
		{
			FRandomStream Random(77);
			auto R = [&Random](float A, float B) { return Random.FRandRange(A, B); };
			auto One = [&](std::initializer_list<const TCHAR*> Codes) { return AshenWild::Seen(*(Codes.begin() + Random.RandHelper(Codes.size()))) * R(0.85f, 1.15f); };
			struct FGreen { const TCHAR* Model; AshenWild::ESort Sort; float Small, Big; };
			using ESort = AshenWild::ESort;
			static const FGreen Greens[] = { { TEXT("wd_grass"), ESort::Low, 0.7f, 1.4f }, { TEXT("wd_tall"), ESort::Low, 0.4f, 0.7f }, { TEXT("wd_fern_a"), ESort::Low, 0.4f, 0.8f }, { TEXT("wd_grass"), ESort::Low, 0.5f, 1.f },
				{ TEXT("wd_rock_b"), ESort::Stone, 0.10f, 0.26f }, { TEXT("wd_lily"), ESort::Low, 0.6f, 1.1f }, { TEXT("wd_reed"), ESort::Low, 0.45f, 0.85f } };
			AshenWild::FKind Kinds_[UE_ARRAY_COUNT(Greens)];
			for (const TSharedPtr<FJsonValue>& Row : Rows)
			{
				const TArray<TSharedPtr<FJsonValue>>& V = Row->AsArray();
				const int32 Which = FMath::Clamp(static_cast<int32>(V[0]->AsNumber()), 0, UE_ARRAY_COUNT(Greens) - 1);
				const FGreen& Green = Greens[Which];
				// Kept short, as a lawn is; and lawns there are only in the Hollow.
				if (Which == 0 && TownNow != 0)
				{
					continue;
				}
				const float Size = Which == 0 ? R(0.42f, 0.6f) : R(Green.Small, Green.Big);
				const FVector At = GetActorLocation() + Plan().Place(V[1]->AsNumber(), V[3]->AsNumber(), V[2]->AsNumber());
				Kinds_[Which].Places.Add(FTransform(FRotator(0.f, R(0.f, 360.f), 0.f), At, FVector(Which == 0 ? Size * 1.5f : Size, Which == 0 ? Size * 1.5f : Size, Size * R(0.8f, 1.2f))));
				Kinds_[Which].First.Add(Which == 4 ? One({ TEXT("8C8C84"), TEXT("7A766C") }) : Which == 5 ? One({ TEXT("5A8A3A") }) : One({ TEXT("4A6A34"), TEXT("56703A"), TEXT("425E30") }) * 0.8f);
				Kinds_[Which].Second.Add(Which == 4 ? One({ TEXT("6E7A44") }) : Which == 5 ? One({ TEXT("F0C8D8") }) : Which == 6 ? One({ TEXT("5A3A20") }) : One({ TEXT("F0E060"), TEXT("F08AB0"), TEXT("FFFFFF"), TEXT("B08AFF") }));
			}
			for (int32 Which = 0; Which < UE_ARRAY_COUNT(Greens); ++Which)
			{
				if (UInstancedStaticMeshComponent* Grown = AshenWild::Plant(this, Greens[Which].Model, Greens[Which].Sort, Kinds_[Which]))
				{
					Made.Add(Grown);
				}
			}
		}
	}

	// Where nobody walks: the canal, the flower beds and inside the houses. The camera passes over them.
	auto Block = [this](const FVector& Centre, const FVector& Half)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Box->SetupAttachment(RootComponent);
		Box->SetBoxExtent(Half);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->RegisterComponent();
		Box->SetRelativeLocation(Centre);
		Made.Add(Box);
	};
	for (const FBox2D& Area : Plan().Blocks)
	{
		const FVector A = Plan().Place(Area.Min.X, Area.Min.Y, 0.0), B = Plan().Place(Area.Max.X, Area.Max.Y, 0.0);
		Block((A + B) / 2.0 + FVector(0.0, 0.0, 400.0), FVector(FMath::Abs(A.X - B.X) / 2.0, FMath::Abs(A.Y - B.Y) / 2.0, 600.0));
	}
	for (const FPlanTown::FTree& Tree : Plan().Trees)
	{
		Block(Tree.At + FVector(0.0, 0.0, 120.0), FVector(26.0, 26.0, 120.0) * Tree.Size);
	}

	// Every lantern, brazier and lit window of any size.
	for (const FPlanTown::FLamp& Each : Plan().Lamps)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->IntensityUnits = ELightUnits::Candelas;
		Lamp->Intensity = FMath::Clamp(9.f + FMath::Sqrt(Each.Glow) * 1.3f, 11.f, 58.f);
		Lamp->AttenuationRadius = FMath::Clamp(520.f + FMath::Sqrt(Each.Glow) * 16.f, 560.f, 1300.f);
		Lamp->LightColor = FMath::Lerp(Each.Colour, FLinearColor(1.f, 0.72f, 0.42f), 0.35f).ToFColor(true);
		Lamp->SourceRadius = 12.f;
		Lamp->CastShadows = false;
		Lamp->RegisterComponent();
		Lamp->SetRelativeLocation(Each.At + FVector(0.0, 0.0, 14.0));
		Made.Add(Lamp);
		Lamps.Add(Lamp);
	}

	// Evening: a low warm sun over the west wall, a violet sky, and haze along the streets.
	if (UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		UStaticMeshComponent* Sky = NewObject<UStaticMeshComponent>(this);
		Sky->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Sky->SetStaticMesh(Ball);
		Sky->SetupAttachment(RootComponent);
		Sky->SetCollisionProfileName(TEXT("NoCollision"));
		Sky->SetCastShadow(false);
		Sky->bAffectDynamicIndirectLighting = false;
		Sky->bAffectDistanceFieldLighting = false;
		Sky->RegisterComponent();
		Sky->SetRelativeScale3D(FVector(2400.f));
		if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Town/M_TownSky.M_TownSky")); Paint && TownNow == 0)
		{
			Sky->SetMaterial(0, Paint);
		}
		else if (UMaterialInterface* Open = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_WildSky.M_WildSky")))
		{
			// A.D paints these over a darker screen: a third of the way to grey keeps the hue without drowning the town in it.
			auto Plain = [](const TCHAR* Code) { const FColor C = FColor::FromHex(Code); const float Grey = (C.R * 0.3f + C.G * 0.55f + C.B * 0.15f) / 255.f; return FMath::Lerp(FLinearColor(C.R / 255.f, C.G / 255.f, C.B / 255.f), FLinearColor(Grey, Grey, Grey), 0.42f); };
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Open, Sky);
			Own->SetVectorParameterValue(TEXT("Top"), Plain(Weathers.Top));
			Own->SetVectorParameterValue(TEXT("Mid"), Plain(Weathers.Mid));
			Own->SetVectorParameterValue(TEXT("Fg"), Plain(Weathers.Fog));
			Own->SetVectorParameterValue(TEXT("Far"), Plain(Weathers.Far));
			Own->SetVectorParameterValue(TEXT("SunColour"), Plain(Weathers.Glow));
			Own->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(0.42f, -0.72f, 0.16f));
			Own->SetScalarParameterValue(TEXT("Cloud"), Weathers.Cloud);
			Own->SetScalarParameterValue(TEXT("Hz"), 0.10f);
			Own->SetScalarParameterValue(TEXT("Saw"), Weathers.Saw);
			Own->SetScalarParameterValue(TEXT("Stars"), Weathers.Stars);
			Own->SetScalarParameterValue(TEXT("Power"), 1.9f);
			Sky->SetMaterial(0, Own);
		}
		Made.Add(Sky);
	}
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->Intensity = Weathers.SunPower;
	Sun->LightColor = TownNow ? FMath::Lerp(FLinearColor(FColor::FromHex(Weathers.Sun)), FLinearColor(1.f, 0.95f, 0.9f), 0.4f).ToFColor(true) : FColor::FromHex(Weathers.Sun);
	Sun->DynamicShadowDistanceMovableLight = 9000.f;
	Sun->RegisterComponent();
	Sun->SetRelativeRotation(FRotator(-31.f, 58.f, 0.f));
	Made.Add(Sun);
	Heaven.Add(Sun);
	USkyLightComponent* Dome = NewObject<USkyLightComponent>(this);
	Dome->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Dome->SetupAttachment(RootComponent);
	Dome->SetMobility(EComponentMobility::Movable);
	Dome->bRealTimeCapture = true;
	Dome->Intensity = Weathers.AirPower;
	Dome->RegisterComponent();
	Made.Add(Dome);
	Heaven.Add(Dome);
	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(this);
	Haze->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Haze->SetupAttachment(RootComponent);
	Haze->FogDensity = Weathers.FogThick;
	Haze->FogHeightFalloff = 0.12f;
	Haze->StartDistance = 1800.f;
	Haze->FogMaxOpacity = 0.75f;
	Haze->RegisterComponent();
	Haze->SetFogInscatteringColor(TownNow ? FLinearColor(FColor::FromHex(Weathers.Fog)) * 1.6f : FLinearColor(0.11f, 0.07f, 0.055f));
	Made.Add(Haze);
	Heaven.Add(Haze);
	USceneComponent* Finish = AshenGrade::Add(this, AshenGrade::EMood::Dusk);
	Made.Add(Finish);
	Heaven.Add(Finish);
}

void AAshenTown::Populate()
{
	bPeopled = true;
	int32 Keepers = 0;
	for (const FPlanTown::FFolk& One : Plan().Folk)
	{
		FActorSpawnParameters How;
		How.Owner = this;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Those who kept the stalls about the crystal keep them in the market now.
		FVector Stands = GetActorLocation() + One.At;
		float Looks = One.Yaw;
		if (One.bStall && IsValid(Court))
		{
			FVector Behind;
			if (!Court->Counter(Keepers++, Behind, Looks))
			{
				continue;
			}
			Stands = FVector(Behind.X, Behind.Y, Stands.Z);
		}
		if (AAshenVillager* Who = GetWorld()->SpawnActor<AAshenVillager>(Stands, FRotator(0.f, Looks, 0.f), How))
		{
			TArray<FVector> Round;
			for (const FVector& Step : One.Round)
			{
				Round.Add(GetActorLocation() + Step);
			}
			FAshenPalette Look(One.Cloth, One.Second, One.Hair);
			Look.Skinned(One.Skin);
			Who->Settle(One.Parts, Look, One.Stature, Round, One.Pace, One.bTalks, One.Name, One.Broad, One.Skin + FMath::Abs(int32(One.Yaw)));
		}
	}
}

FString AAshenTown::NameOf(int32 Town, FString* Under)
{
	const FAshenTownRow Row = AshenData::Row<FAshenTownRow>(TEXT("DT_Towns"), FName(*FString::Printf(TEXT("T%d"), FMath::Max(Town, 0) % Towns)));
	if (Under)
	{
		*Under = Row.Subtitle;
	}
	// Past the sixth they come round again, each older than the last.
	static const TCHAR* Again[] = { TEXT(""), TEXT(" II"), TEXT(" III"), TEXT(" IV"), TEXT(" V") };
	return Row.DisplayName + Again[FMath::Clamp(Town / Towns, 0, 4)];
}

int32 AAshenTown::Standing()
{
	return TownNow;
}

void AAshenTown::Weather(float DeltaSeconds)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera || IsHidden() || Built == INDEX_NONE || !GetWorld()->IsGameWorld())
	{
		if (Motes)
		{
			Motes->SetVisibility(false);
		}
		return;
	}
	const FTownAir& Air = AirOf(Built);
	const FVector Eye = Camera->GetCameraLocation(), Room(1500.0, 1500.0, 850.0);
	if (!Motes)
	{
		Motes = NewObject<UInstancedStaticMeshComponent>(this);
		Motes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Motes->SetupAttachment(RootComponent);
		Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Motes->SetCanEverAffectNavigation(false);
		Motes->SetCastShadow(false);
		Motes->bAffectDynamicIndirectLighting = false;
		Motes->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow")))
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Motes);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), FLinearColor(FColor::FromHex(Air.Mote)));
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), FLinearColor(FColor::FromHex(Air.Mote)));
			Own->SetScalarParameterValue(TEXT("Power"), Air.Shine);
			Motes->SetMaterial(0, Own);
		}
		TArray<FTransform> First;
		First.Init(FTransform(FQuat::Identity, Eye, FVector::ZeroVector), Air.Many);
		Motes->AddInstances(First, false, true);
		for (int32 Index = 0; Index < Air.Many; ++Index)
		{
			MotePlaces.Add(FVector4(Eye.X + FMath::FRandRange(-Room.X, Room.X), Eye.Y + FMath::FRandRange(-Room.Y, Room.Y), Eye.Z + FMath::FRandRange(-250.0, Room.Z - 250.0), FMath::FRand()));
		}
	}
	Motes->SetVisibility(true);
	const double Now = GetWorld()->GetTimeSeconds();
	TArray<FTransform> Placed;
	Placed.Reserve(MotePlaces.Num());
	for (FVector4& Mote : MotePlaces)
	{
		FVector At(Mote.X, Mote.Y, Mote.Z);
		At += (Air.Wind * (0.7 + 0.6 * Mote.W) + FVector(FMath::Sin(Now * 0.8 + Mote.W * 40.0), FMath::Cos(Now * 0.7 + Mote.W * 60.0), 0.4 * FMath::Sin(Now + Mote.W * 30.0)) * 22.0) * DeltaSeconds;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Off = At[Axis] - Eye[Axis];
			At[Axis] += Off > Room[Axis] ? -2.0 * Room[Axis] : Off < -Room[Axis] ? 2.0 * Room[Axis] : 0.0;
		}
		const double Up = At.Z - Eye.Z + 250.0;
		At.Z += Up > Room.Z ? -Room.Z : Up < 0.0 ? Room.Z : 0.0;
		Mote = FVector4(At, Mote.W);
		const double Glimmer = Air.Shine > 1.f ? 0.55 + 0.45 * FMath::Sin(Now * (1.3 + Mote.W) + Mote.W * 50.0) : 1.0;
		Placed.Add(FTransform(FQuat::Identity, At, FVector(Air.Size * (0.6 + 0.8 * Mote.W) * Glimmer * FMath::Clamp((FVector::Dist(At, Eye) - 110.0) / 260.0, 0.0, 1.0))));
	}
	Motes->BatchUpdateInstancesTransforms(0, Placed, true, true, true);
}

void AAshenTown::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UAshenGame* Game = UAshenGame::Get(this);
	const FString Asked = GetWorld()->URL.GetOption(TEXT("Town="), TEXT(""));
	const int32 Town = !Asked.IsEmpty() ? FCString::Atoi(*Asked) : PreviewTown >= 0 ? PreviewTown : Game ? Game->TownIndex() : 0;
	if (Built == INDEX_NONE)
	{
		Build(Town);
	}
	Weather(DeltaSeconds);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!bTableSet && Player && GetWorld()->IsGameWorld())
	{
		SetWarTable();
	}
	if (!bPeopled && Player)
	{
		Populate();
	}
	UntilShade -= DeltaSeconds;
	if (Player && UntilShade <= 0.f && !IsHidden())
	{
		UntilShade = 0.7f;
		AshenGrade::Shade(Lamps, Player->GetActorLocation(), 3);
	}
	if (!Player || bPlayerPlaced)
	{
		return;
	}
	bPlayerPlaced = true;

	const FTransform Start = Arrival(Player->GetSimpleCollisionHalfHeight());
	Player->SetActorLocationAndRotation(Start.GetLocation(), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
	if (APlayerController* Controller = Cast<APlayerController>(Player->GetController()))
	{
		Controller->SetControlRotation(FRotator(-8.f, 0.f, 0.f));
		if (UFunction* SetRespawn = Controller->FindFunction(TEXT("Set Respawn Transform")))
		{
			FTransform Parameters = Start;
			Controller->ProcessEvent(SetRespawn, &Parameters);
		}
	}
}

TSharedPtr<FAshenChart> AAshenTown::Chart()
{
	// Once everything has had time to arrive.
	if (!Drawn_ && GetGameTimeSinceCreation() > 2.5f)
	{
		Drawn_ = MakeShared<FAshenChart>();
		FBox2D All(ForceInit);
		using M = FAshenChart::EMark;
		for (const AAshenShop::FDoor& Door : AAshenShop::Doors())
		{
			Drawn_->Marks.Add({ FVector2D(GetActorLocation() + Door.At), M::Shop, Door.Title });
		}
		for (int32 Index = 0; Index < Plan().Stations.Num(); ++Index)
		{
			if (Index >= 2)
			{
				Drawn_->Marks.Add({ FVector2D(GetStationLocation(Index)), Index == 2 ? M::Gate : M::Spot, Index == 2 ? TEXT("The portal") : Index == 3 ? TEXT("Save crystal") : StationName(Index) });
			}
		}
		Drawn_->Marks.Add({ FVector2D(WarTable), M::Boss, TEXT("War Table") });
		if (Fountain)
		{
			Drawn_->Marks.Add({ FVector2D(Fountain->GetComponentLocation()), M::Safe, TEXT("Fountain") });
		}
		for (const FAshenChart::FMark& Each : Drawn_->Marks)
		{
			All += Each.At;
		}
		const FVector2D Size = All.GetSize();
		Drawn_->Photograph(this, FVector(All.GetCenter(), GetActorLocation().Z), FMath::Max(Size.X, Size.Y) * 0.5f + 1100.f);
	}
	return Drawn_;
}
