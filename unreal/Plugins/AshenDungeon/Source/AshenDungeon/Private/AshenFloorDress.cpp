#include "AshenFloor.h"
#include "AshenChart.h"
#include "AshenBossComponent.h"

#include "AshenCombat.h"
#include "AshenDyes.h"
#include "AshenKitComponent.h"
#include "AshenModels.h"
#include "AshenMonster.h"
#include "AshenSave.h"
#include "AshenVillager.h"
#include "AshenRelics.h"
#include "AshenTown.h"
#include "AshenVoice.h"
#include "AshenWild.h"
#include "AshenZone.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// What a floor is dressed in: walls and ceilings of its own kind, what grows and lies about, its gate, and what can be found.

float AAshenFloor::CeilingAt(int32 X, int32 Y) const
{
	const int32 Index = Y * FAshenFloorLayout::SizeX + X;
	return Heights.IsValidIndex(Index) && Heights[Index] > 0.f ? Heights[Index] : WallHeight;
}

FString AAshenFloor::Title() const
{
	return FString::Printf(TEXT("Floor %d - %s"), FloorNumber, ZoneHere().Name);
}

void AAshenFloor::Decorate(int32 LayoutSeed)
{
	static const FName Tag(TEXT("AshenStone"));
	TInlineComponentArray<UStaticMeshComponent*> Old(this);
	for (UStaticMeshComponent* Mesh : Old)
	{
		if (Mesh->ComponentHasTag(Tag))
		{
			Mesh->DestroyComponent();
		}
	}
	const FAshenZone Zone = ZoneHere();
	using EWall = FAshenZone::EWall;

	TMap<FString, UInstancedStaticMeshComponent*> Kits;
	auto PutAs = [&](const TCHAR* Group, const TCHAR* Name, const FTransform& At, const FLinearColor& Tone, bool bShadow)
	{
		const FString Key = FString::Printf(TEXT("%s|%.2f%.2f%.2f"), Name, Tone.R, Tone.G, Tone.B);
		UInstancedStaticMeshComponent*& Kit = Kits.FindOrAdd(Key);
		if (!Kit)
		{
			UStaticMesh* Mesh = AshenModels::Pack(Group, Name);
			if (!Mesh)
			{
				return false;
			}
			Kit = NewObject<UInstancedStaticMeshComponent>(this);
			Kit->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Kit->ComponentTags.Add(Tag);
			Kit->SetStaticMesh(Mesh);
			Kit->SetMobility(EComponentMobility::Movable);
			Kit->SetupAttachment(RootComponent);
			Kit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Kit->SetCanEverAffectNavigation(false);
			Kit->SetCastShadow(bShadow);
			Kit->RegisterComponent();
			for (int32 Slot = 0; Slot < Kit->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Base = Kit->GetMaterial(Slot);
				FLinearColor Own;
				const FString Sort = Base ? Base->GetName() : FString();
				if (Base && Base->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColorFactor")), Own))
				{
					// Stairs and galleries came in flat colours: they are cut from the same stone as the walls. The sixth is iron.
					if (UMaterialInterface* Hewn = FCString::Strstr(Name, TEXT("dk_vt_")) && Sort != TEXT("m6") ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Packs/Dungeon/M_AshenStone.M_AshenStone")) : nullptr)
					{
						Base = Hewn;
						Own = Sort == TEXT("m0") ? FLinearColor(0.17f, 0.15f, 0.13f) : Sort == TEXT("m2") ? FLinearColor(0.21f, 0.19f, 0.165f) : Sort == TEXT("m4") ? FLinearColor(0.07f, 0.06f, 0.05f)
							: Sort == TEXT("m1") ? FLinearColor(0.12f, 0.1f, 0.09f) : FLinearColor(0.145f, 0.13f, 0.11f);
					}
					UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base, Kit);
					Dyed->SetVectorParameterValue(TEXT("BaseColorFactor"), Own * Tone);
					if (FCString::Strstr(Name, TEXT("statue")) || Zone.Weather == FAshenZone::EWeather::Snow || Zone.Weather == FAshenZone::EWeather::Embers)
					{
						Dyed->SetScalarParameterValue(TEXT("Moss"), 0.f);
					}
					Kit->SetMaterial(Slot, Dyed);
				}
			}
		}
		Kit->AddInstance(At, /*bWorldSpace*/ true);
		return true;
	};
	auto Stone = [&](const TCHAR* Name, const FVector& At, float Yaw, const FVector& Scale, bool bShadow = true) { return PutAs(TEXT("Dungeon"), Name, FTransform(FRotator(0.f, Yaw, 0.f), At, Scale), Zone.Stone, bShadow); };
	auto Wild = [&](const TCHAR* Name, const FVector& At, float Yaw, const FVector& Scale, bool bShadow = true, const FLinearColor& Tone = FLinearColor::White)
	{
		return PutAs(FString(Name).StartsWith(TEXT("dk_")) ? TEXT("Dungeon") : FString(Name).StartsWith(TEXT("nt_")) ? TEXT("Wilds") : TEXT("Nature"), Name, FTransform(FRotator(0.f, Yaw, 0.f), At, Scale), Tone, bShadow);
	};

	FRandomStream Random(LayoutSeed);
	auto R = [&Random](float A, float B) { return Random.FRandRange(A, B); };
	auto Pick = [&Random](std::initializer_list<const TCHAR*> Names) { return *(Names.begin() + Random.RandHelper(Names.size())); };
	const float Across = CellSize / 100.f;
	const bool bIce = Zone.Weather == FAshenZone::EWeather::Snow, bLava = Zone.Pools == FAshenZone::EPool::Lava, bCrypt = FCString::Strstr(Zone.Name, TEXT("Crypts")) || FCString::Strstr(Zone.Name, TEXT("Depths"));
	const FLinearColor RockTone = bIce ? FLinearColor(1.9f, 2.1f, 2.5f) : bLava ? FLinearColor(0.55f, 0.42f, 0.38f) : FLinearColor(0.8f, 0.8f, 0.92f);
	bool bPillars = false;
	// Lights that things on the floor give off: not too many, nor too near each other.
	TArray<FVector> Glows;
	auto Glow = [&](const FVector& At, const FColor& Colour, float Strength, float Far)
	{
		if (Glows.Num() >= 16 || Glows.ContainsByPredicate([&At](const FVector& Other) { return FVector::Dist2D(Other, At) < 900.0; }))
		{
			return;
		}
		Glows.Add(At);
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = Far;
		Light->LightColor = Colour;
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetWorldLocation(At);
	};

	// What grows and crumbles: sort 0 is a bush, 1 low growth, 2 stone.
	TMap<TPair<FString, int32>, AshenWild::FKind> Sown;
	auto Sow = [&](const TCHAR* Name, int32 Sort, const FVector& At, float Size, const TCHAR* First, const TCHAR* Second)
	{
		AshenWild::FKind& Kind = Sown.FindOrAdd({ FString(Name), Sort });
		Kind.Places.Add(FTransform(FRotator(0.f, R(0, 360), 0.f), At, FVector(Size, Size, Size * R(0.8f, 1.2f))));
		Kind.First.Add(AshenWild::Seen(First) * R(0.85f, 1.15f));
		Kind.Second.Add(AshenWild::Seen(Second) * R(0.85f, 1.15f));
	};

	// Overhead there are only leaves: masses of them, broad and shallow, with the limbs that bear them reaching out from the trees.
	auto Canopy = [&](const FVector& At, float Size) { Sow(Pick({ TEXT("nt_canopy_a"), TEXT("nt_canopy_b") }), 0, At, Size, Pick({ TEXT("3E5A2A"), TEXT("4A6630"), TEXT("365026") }), TEXT("4A3A28")); };
	auto Bough = [&](const FVector& At, float Yaw, float Size)
	{
		const FString File = Pick({ TEXT("cn_bough_a"), TEXT("cn_bough_b"), TEXT("cn_bough_c") });
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), *File, *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			return;
		}
		TObjectPtr<UInstancedStaticMeshComponent>& Kit = Limbs.FindOrAdd(FName(*File));
		if (!IsValid(Kit))
		{
			Kit = NewObject<UInstancedStaticMeshComponent>(this);
			Kit->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Kit->ComponentTags.Add(TEXT("AshenStone"));
			Kit->SetStaticMesh(Mesh);
			Kit->SetupAttachment(RootComponent);
			Kit->SetMobility(EComponentMobility::Movable);
			Kit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Kit->SetCanEverAffectNavigation(false);
			Kit->RegisterComponent();
		}
		Kit->AddInstance(FTransform(FRotator(R(-6, 6), Yaw, 0.f), At, FVector(Size)), true);
		// Leaves along it, so that it goes up into them and not into the air.
		const FVector Out = FRotator(0.f, Yaw, 0.f).Vector();
		Canopy(At + Out * 260.f * Size + FVector(0.f, 0.f, 150.f * Size), R(1.5f, 2.1f) * Size);
		Canopy(At + Out * 410.f * Size + FVector(0.f, 0.f, 190.f * Size), R(1.7f, 2.3f) * Size);
	};
	Limbs.Reset();
	auto Leafage = [&](const FVector& At, float Size) { Sow(Pick({ TEXT("wd_bush_a"), TEXT("wd_bush_b") }), 0, At - FVector(0.f, 0.f, 40.f), Size * 0.46f, Pick({ TEXT("3E5A2A"), TEXT("4A6630"), TEXT("365026") }), TEXT("4A3A28")); };
	for (int32 Y = 0; Y < FAshenFloorLayout::SizeY; ++Y)
	{
		for (int32 X = 0; X < FAshenFloorLayout::SizeX; ++X)
		{
			const EAshenCell Cell = Layout.Get(X, Y);
			FVector Centre = CellLocation(X, Y);
			if (Cell == EAshenCell::Wall)
			{
				continue;
			}
			// Everything is set down from the floor here, whichever level it lies on; on a stair, from its lowest side.
			const FIntPoint Climb = Layout.Climb(X, Y);
			const bool bStep = Climb != FIntPoint::ZeroValue, bKept = Layout.IsKeptClear(X, Y);
			Centre.Z = Layout.LowAt(X, Y) * CellSize;
			const float Top = CeilingAt(X, Y) - Centre.Z;
			if (bStep)
			{
				const FRotator Way(0.f, FVector(Climb.Y, Climb.X, 0.0).Rotation().Yaw - 90.f, 0.f);
				PutAs(TEXT("Dungeon"), TEXT("dk_vt_flight_a"), FTransform(Way, Centre, FVector(Across, Across, FAshenFloorLayout::Rise * 0.5f * CellSize / 80.f)), Zone.Stone, true);
				// A stair one cannot see is a stair one falls down.
				Glow(Centre + FVector(0.0, 0.0, 330.0), FMath::Lerp(FLinearColor(Zone.Torch), FLinearColor(1.f, 0.72f, 0.45f), 0.42f).ToFColor(true), 34.f, 1000.f);
			}
			const bool bStoneFloor = Zone.Walls == EWall::Stone;
			if (Cell != EAshenCell::Pit && !bStep && bStoneFloor && !(Zone.IsForest() && R(0.f, 1.f) < 0.3f))
			{
				Stone(Pick({ TEXT("dk_st_floor_a"), TEXT("dk_st_floor_b"), TEXT("dk_st_floor_c"), TEXT("dk_st_floor_d") }), Centre, 90.f * Random.RandHelper(4), FVector(Across, Across, 1.f), false);
			}
			if (Cell == EAshenCell::Pit)
			{
				if (bLava)
				{
					Glow(Centre + FVector(0.f, 0.f, 60.f), FColor(255, 110, 30), 45.f, 900.f);
				}
				else if (Zone.Pools == FAshenZone::EPool::Water && R(0.f, 1.f) < 0.2f)
				{
					Wild(Pick({ TEXT("nt_rock_a"), TEXT("nt_rock_c") }), Centre + FVector(R(-40, 40), R(-40, 40), -55.f), R(0, 360), FVector(R(0.4f, 0.8f)), false, RockTone);
				}
				if (Zone.Pools == FAshenZone::EPool::Water)
				{
					// The bed, which can be seen now, and what stands in it.
					for (int32 Bit = 0; Bit < 7; ++Bit)
					{
						Sow(Pick({ TEXT("wd_rock_a"), TEXT("wd_rock_b"), TEXT("wd_rock_c") }), 2, Centre + FVector(R(-74, 74), R(-74, 74), -172.f), R(0.08f, 0.5f), Pick({ TEXT("6A6458"), TEXT("7E786A"), TEXT("565A50") }), TEXT("4E5A38"));
					}
					if (Zone.IsForest() && R(0, 1) < 0.7f) Sow(TEXT("wd_lily"), 1, Centre + FVector(R(-50, 50), R(-50, 50), -31.f), R(0.6f, 1.f), TEXT("5A8A3A"), TEXT("F0C8D8"));
				}
			}
			// Overhead.
			const float Hang = R(0.f, 1.f);
			const FVector High(Centre.X + R(-50, 50), Centre.Y + R(-50, 50), Centre.Z + Top);
			if (Zone.IsForest())
			{
				if (Hang < 0.62f)
				{
					Canopy(High - FVector(0.f, 0.f, R(40, 190)), R(2.f, 3.2f));
				}
				else if (Hang < 0.68f)
				{
					Wild(Pick({ TEXT("dk_ov_ivy_a"), TEXT("dk_ov_ivy_b") }), High, R(0, 360), FVector(1.2f, 1.f, R(1.5f, 3.2f)), false);
				}
			}
			else if (Zone.Walls == EWall::Rock || Zone.Walls == EWall::Basalt)
			{
				if (Hang < 0.2f)
				{
					Wild(bIce ? Pick({ TEXT("dk_ic_tite_a"), TEXT("dk_ic_tite_b") }) : Pick({ TEXT("dk_cv_tite_a"), TEXT("dk_cv_tite_b"), TEXT("dk_cv_tite_c") }), High, R(0, 360), FVector(R(1.2f, 2.4f), R(1.2f, 2.4f), R(1.f, 2.6f)), false,
						bLava ? FLinearColor(0.5f, 0.4f, 0.38f) : FLinearColor::White);
				}
			}
			else if (Hang < 0.035f)
			{
				Stone(TEXT("dk_dr_chain_a"), High - FVector(0.f, 0.f, 162.f * 2.f), R(0, 360), FVector(1.f, 1.f, 2.f), false);
			}

			if (Cell == EAshenCell::Pillar)
			{
				if (Zone.Walls == EWall::Stone && !Zone.IsForest())
				{
					const float Wide = 2.5f, Base = 30.f * Wide, Cap = 28.f * Wide;
					bPillars = Stone(TEXT("dk_pl_base"), Centre, 0.f, FVector(Wide));
					Stone(R(0, 1) < 0.5f ? TEXT("dk_pl_shaft_a") : TEXT("dk_pl_shaft_b"), Centre + FVector(0.f, 0.f, Base), 0.f, FVector(Wide * 1.6f, Wide * 1.6f, (Top - Base - Cap) / 100.f));
					Stone(TEXT("dk_pl_cap"), Centre + FVector(0.f, 0.f, Top - Cap), 0.f, FVector(Wide));
				}
				else if (Zone.IsForest())
				{
					// A great tree holds up the roof of leaves.
					bPillars = Wild(Pick({ TEXT("nt_trunk_a"), TEXT("nt_trunk_b") }), Centre, R(0, 360), FVector(1.05f, 1.05f, Top / 800.f));
					const float First = R(0, 360);
					for (int32 Limb = 0; Limb < 5; ++Limb)
					{
						const float Yaw = First + Limb * 72.f + R(-16, 16);
						Bough(Centre + FRotator(0.f, Yaw, 0.f).Vector() * 45.f + FVector(0.f, 0.f, Top * R(0.55f, 0.76f)), Yaw, R(0.95f, 1.3f));
					}
					Canopy(Centre + FVector(0.f, 0.f, Top * 0.86f), 3.2f);
					for (int32 Ring = 0; Ring < 5; ++Ring)
					{
						const float Angle = UE_TWO_PI * Ring / 5.f + R(-0.3f, 0.3f);
						Wild(Pick({ TEXT("pr_mush0"), TEXT("pr_mush1") }), Centre + FVector(FMath::Cos(Angle) * 105.f, FMath::Sin(Angle) * 105.f, 0.f), R(0, 360), FVector(R(0.5f, 0.9f)), false);
					}
					Glow(Centre + FVector(110.f, 60.f, 50.f), FColor(130, 240, 210), 12.f, 520.f);
				}
				else if (Zone.Walls == EWall::Basalt)
				{
					bPillars = Wild(Pick({ TEXT("pr_basalt0"), TEXT("pr_basalt1") }), Centre, R(0, 360), FVector(1.7f, 1.7f, Top / 100.f), true, RockTone);
					Wild(Pick({ TEXT("pr_basalt0"), TEXT("pr_basalt1") }), Centre + FVector(40.f, 30.f, 0.f), R(0, 360), FVector(1.4f, 1.4f, Top / 220.f), true, RockTone);
				}
				else
				{
					bPillars = Wild(Pick({ TEXT("nt_column_a"), TEXT("nt_column_b") }), Centre, R(0, 360), FVector(1.1f, 1.1f, Top / 800.f), true, RockTone);
				}
			}

			// What lies about in the open.
			if (Cell == EAshenCell::Floor && !bStep)
			{
				// Nothing big by a stair or under a gallery.
				const float Lot = bKept ? 1.f : R(0.f, 1.f);
				const FVector At = Centre + FVector(R(-55, 55), R(-55, 55), 0.f);
				bool bBeside = false;
				for (const FIntPoint Side : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					bBeside |= Layout.Get(X + Side.X, Y + Side.Y) == EAshenCell::Wall;
				}
				auto Spot = [&]() { return Centre + FVector(R(-74, 74), R(-74, 74), -2.f); };
				if (Zone.IsForest())
				{
					// Grass comes up wherever the light falls, thickest by the walls.
					for (int32 Tuft = 0; Tuft < (bBeside ? 9 : 4); ++Tuft)
					{
						Sow(TEXT("wd_grass"), 1, Spot(), R(0.5f, 1.1f), Pick({ TEXT("4A5E30"), TEXT("425A2C"), TEXT("5A6A34") }), TEXT("E8D890"));
					}
					if (R(0, 1) < 0.10f) Sow(TEXT("wd_tall"), 1, Spot(), R(0.4f, 0.65f), TEXT("5C7A34"), Pick({ TEXT("F0E060"), TEXT("F08AB0"), TEXT("B08AFF"), TEXT("FFFFFF") }));
					if (bBeside && R(0, 1) < 0.5f) Sow(Pick({ TEXT("wd_fern_a"), TEXT("wd_fern_b") }), 1, Spot(), R(0.6f, 1.1f), TEXT("4E7A32"), TEXT("6A5A34"));
					if (bBeside && R(0, 1) < 0.14f) Sow(Pick({ TEXT("wd_bush_a"), TEXT("wd_bush_b") }), 0, Spot(), R(0.6f, 1.f), TEXT("4A7030"), TEXT("5A4632"));
				}
				// Nothing green grows in the other halls: no light has ever come down here.
				// Broken stone gathers along the edges, and a little of it everywhere.
				const TCHAR* Grit = bIce ? TEXT("A8B8C8") : bLava ? TEXT("3A302C") : bCrypt ? TEXT("5E5866") : Zone.IsForest() ? TEXT("6A6E58") : TEXT("7A7268");
				const TCHAR* Cap = bIce ? TEXT("EEF4FA") : Zone.IsForest() ? TEXT("5C7A34") : Grit;
				for (int32 Bit = 0; Bit < (bBeside ? 4 : 1); ++Bit)
				{
					if (R(0, 1) < 0.6f) Sow(Pick({ TEXT("wd_rock_a"), TEXT("wd_rock_b"), TEXT("wd_rock_c") }), 2, Spot(), FMath::Square(R(0.f, 1.f)) * 0.17f + 0.03f, Grit, Cap);
				}
				if (bIce && bBeside && R(0, 1) < 0.35f) Sow(TEXT("wd_rock_b"), 2, Spot() - FVector(0.f, 0.f, 12.f), R(0.4f, 0.8f), TEXT("D8E4EE"), TEXT("F4F8FC"));
				if (Zone.IsForest())
				{
					for (int32 Tuft = 0; Tuft < 2; ++Tuft)
					{
						if (R(0, 1) < 0.55f)
						{
							Sow(Pick({ TEXT("wd_fern_a"), TEXT("wd_fern_b") }), 1, Centre + FVector(R(-70, 70), R(-70, 70), -3.f), R(0.45f, 0.9f), TEXT("46662E"), TEXT("6A5A34"));
						}
					}
					if (Lot < 0.035f) Wild(Pick({ TEXT("pr_mush0"), TEXT("pr_mush1") }), At, R(0, 360), FVector(R(0.8f, 1.5f)), false);
					else if (Lot < 0.05f) Wild(TEXT("nt_stump"), At, R(0, 360), FVector(R(0.6f, 0.9f)));
					else if (Lot < 0.09f) Wild(Pick({ TEXT("pr_leaf0"), TEXT("pr_leaf1") }), At, R(0, 360), FVector(R(0.6f, 1.2f)), false);
				}
				else if (Zone.Walls == EWall::Basalt)
				{
					if (Lot < 0.02f) { Wild(TEXT("pr_vent"), At, R(0, 360), FVector(R(0.8f, 1.3f)), false); Glow(At + FVector(0.f, 0.f, 70.f), FColor(255, 120, 40), 22.f, 620.f); }
					else if (Lot < 0.06f) Wild(TEXT("pr_shards"), At, R(0, 360), FVector(R(0.6f, 1.3f)), true, FLinearColor(0.5f, 0.45f, 0.55f));
					else if (Lot < 0.075f) Wild(TEXT("pr_anvil"), At, R(0, 360), FVector(1.1f), true, FLinearColor(0.6f, 0.55f, 0.55f));
					else if (Lot < 0.12f) Wild(Pick({ TEXT("dk_vo_vent_a"), TEXT("pr_rubble0"), TEXT("pr_rubble1") }), At, R(0, 360), FVector(R(0.6f, 1.2f)), false, RockTone);
				}
				else if (Zone.Walls == EWall::Rock)
				{
					if (Lot < 0.05f) Wild(bIce ? TEXT("nt_rock_b") : Pick({ TEXT("dk_cv_mite_a"), TEXT("dk_cv_mite_b"), TEXT("nt_rock_a") }), At, R(0, 360), FVector(R(0.4f, 0.8f)), true, bIce ? RockTone : FLinearColor::White);
					else if (Lot < 0.075f && !bIce) { Wild(Pick({ TEXT("dk_cy_clus_a"), TEXT("dk_cy_clus_b") }), At, R(0, 360), FVector(R(0.8f, 1.6f)), false); Glow(At + FVector(0.f, 0.f, 80.f), FColor(90, 190, 255), 24.f, 700.f); }
					else if (Lot < 0.12f) Wild(Pick({ TEXT("pr_rubble0"), TEXT("pr_rubble1") }), At, R(0, 360), FVector(R(0.5f, 1.f)), false, RockTone);
				}
				else if (Lot < 0.035f)
				{
					Stone(Pick({ TEXT("dk_st_rubble_a"), TEXT("dk_st_rubble_b") }), At, R(0, 360), FVector(R(0.8f, 1.3f)), false);
				}
				else if (bCrypt && Lot < 0.055f)
				{
					Stone(Pick({ TEXT("dk_dr_bones_a"), TEXT("dk_dr_bones_b") }), At, R(0, 360), FVector(R(1.f, 1.6f)), false);
				}
			}

			for (const FIntPoint Side : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			{
				const EAshenCell Next = Layout.Get(X + Side.X, Y + Side.Y);
				const FVector Toward(Side.Y * CellSize, Side.X * CellSize, 0.0);
				const FVector Face = Centre + Toward * 0.5f;
				const FVector Out = Toward.GetSafeNormal(), Along(-Out.Y, Out.X, 0.0);
				// A panel's front is its +Y; turn that back toward the open cell.
				const float Yaw = (-Toward).Rotation().Yaw - 90.f;
				if (Next != EAshenCell::Wall)
				{
					// Where a low passage meets a high room, stone over the opening.
					const float Other = CeilingAt(X + Side.X, Y + Side.Y) - Centre.Z;
					if (Other < Top - 20.f && bStoneFloor && Cell != EAshenCell::Pit)
					{
						Stone(TEXT("dk_st_wall_c"), Face + FVector(0.f, 0.f, Other), Yaw, FVector(Across, 1.f, (Top - Other) / 100.f), false);
						Stone(TEXT("dk_st_corn_a"), Face + FVector(0.f, 0.f, Other - 10.f), Yaw, FVector(Across, 1.3f, 1.6f), false);
					}
					if (Cell != EAshenCell::Pit && Next == EAshenCell::Pit && bStoneFloor)
					{
						Stone(TEXT("dk_vt_pedge_a"), Face, Yaw + 180.f, FVector(Across, 1.f, 1.f), false);
					}
					continue;
				}
				if (Zone.Walls == EWall::Stone)
				{
					const int32 Courses = FMath::Max(2, FMath::RoundToInt(Top / 215.f));
					const float Tall = Top / Courses / 100.f;
					const bool bNiche = bCrypt && R(0, 1) < 0.2f;
					for (int32 Course = 0; Course < Courses; ++Course)
					{
						const bool bHole = bNiche && Course == 0;
						Stone(bHole ? Pick({ TEXT("dk_cr_niche_a"), TEXT("dk_cr_niche_b") }) : R(0, 1) < 0.06f ? Pick({ TEXT("dk_st_wallx_a"), TEXT("dk_st_wallx_b") })
							: Pick({ TEXT("dk_st_wall_a"), TEXT("dk_st_wall_b"), TEXT("dk_st_wall_c"), TEXT("dk_st_wall_d"), TEXT("dk_st_wall_e") }), Face + FVector(0.f, 0.f, Course * Tall * 100.f), Yaw, FVector(Across, 1.f, Tall), false);
					}
					Stone(Pick({ TEXT("dk_st_plinth_a"), TEXT("dk_st_plinth_b") }), Face, Yaw, FVector(Across, 1.2f, 1.5f), false);
					Stone(TEXT("dk_st_corn_a"), Face + FVector(0.f, 0.f, Top - 34.f), Yaw, FVector(Across, 1.4f, 1.5f), false);
					if (Zone.IsForest())
					{
						if (R(0, 1) < 0.45f) Stone(Pick({ TEXT("dk_ov_ivy_a"), TEXT("dk_ov_ivy_b") }), Face - Out * 12.f + FVector(0.f, 0.f, R(Top * 0.45f, Top * 0.95f)), Yaw, FVector(1.5f, 1.4f, R(1.6f, 3.4f)), false);
						if (R(0, 1) < 0.22f) Stone(TEXT("dk_ov_root_a"), Face - Out * 6.f, Yaw, FVector(R(1.3f, 2.2f)), false);
						if (R(0, 1) < 0.12f) Wild(Pick({ TEXT("nt_trunk_a"), TEXT("nt_trunk_b") }), Face - Out * 8.f, R(0, 360), FVector(0.55f, 0.55f, Top / 800.f));
					}
				}
				else if (Zone.Walls == EWall::Forest)
				{
					// The woods themselves: trunks half sunk in the dark, with leaves at every height.
					if (((X * 7 + Y * 13) & 1) == 0 || R(0, 1) < 0.35f)
					{
						Wild(Pick({ TEXT("nt_trunk_a"), TEXT("nt_trunk_b") }), Face - Out * R(0, 18) + Along * R(-35, 35), R(0, 360), FVector(R(0.55f, 0.9f), R(0.55f, 0.9f), Top / 800.f));
						if (R(0, 1) < 0.4f)
						{
							const float Reach = (-Out).Rotation().Yaw + R(-35, 35);
							Bough(Face - Out * 5.f + FVector(0.f, 0.f, Top * R(0.5f, 0.75f)), Reach, R(0.7f, 1.05f));
						}
					}
					Leafage(Face - Out * R(0, 20) + Along * R(-30, 30) - FVector(0.f, 0.f, 12.f), R(2.2f, 3.2f));
					for (int32 Mass = 0; Mass < 2; ++Mass)
					{
						Leafage(Face + Along * R(-50, 50) + FVector(0.f, 0.f, Top * (0.3f + 0.3f * Mass) + R(-60, 60)), R(3.4f, 5.f));
					}
				}
				else
				{
					const bool bBasalt = Zone.Walls == EWall::Basalt;
					const int32 Courses = FMath::Max(2, FMath::RoundToInt(Top / (bBasalt ? 330.f : 260.f)));
					for (int32 Course = 0; Course < Courses; ++Course)
					{
						const FVector At = Face + Along * R(-22, 22) + FVector(0.f, 0.f, Course * Top / Courses - 12.f);
						if (bBasalt)
						{
							Wild(Pick({ TEXT("pr_bwall0"), TEXT("pr_bwall1") }), At, Yaw + (R(0, 1) < 0.5f ? 180.f : 0.f), FVector(1.75f, R(1.3f, 2.4f), Top / Courses / 66.f), false, RockTone * 1.5f);
						}
						else
						{
							Wild(Pick({ TEXT("nt_crag_a"), TEXT("nt_crag_b"), TEXT("nt_crag_c") }), At - FVector(0.f, 0.f, 30.f), Yaw + (R(0, 1) < 0.5f ? 180.f : 0.f) + R(-9, 9), FVector(R(1.15f, 1.45f), R(0.95f, 1.4f), Top / Courses / 118.f), false, RockTone);
						}
					}
					if (bBasalt && R(0, 1) < 0.3f)
					{
						Wild(Pick({ TEXT("dk_vo_basalt_a"), TEXT("dk_vo_basalt_b") }), Face - Out * 22.f + Along * R(-30, 30), R(0, 360), FVector(R(1.2f, 2.f)), true, RockTone * 1.4f);
					}
					if (!bBasalt && !bIce && R(0, 1) < 0.07f)
					{
						Wild(Pick({ TEXT("dk_cy_clus_a"), TEXT("dk_cy_clus_b") }), Face - Out * 26.f + FVector(0.f, 0.f, R(0, 1) < 0.5f ? 0.f : R(120, 340)), R(0, 360), FVector(R(1.2f, 2.4f)), false);
						Glow(Face - Out * 90.f + FVector(0.f, 0.f, 160.f), FColor(90, 190, 255), 26.f, 760.f);
					}
				}
				if (Cell == EAshenCell::Floor && !bKept && Zone.Walls == EWall::Stone && R(0, 1) < 0.17f)
				{
					Stone(bCrypt ? Pick({ TEXT("dk_dr_urn_a"), TEXT("dk_dr_bones_a"), TEXT("dk_dr_candle_a"), TEXT("dk_dr_statue_a"), TEXT("dk_dr_bones_b") })
						: Pick({ TEXT("dk_dr_barrel_a"), TEXT("dk_dr_crate_a"), TEXT("dk_dr_urn_a"), TEXT("dk_dr_debris_a"), TEXT("dk_dr_debris_b"), TEXT("dk_dr_candle_a"), TEXT("dk_dr_statue_a") }),
						Centre + Out * (CellSize * 0.5f - 42.f), R(0, 360), FVector(1.3f));
				}
			}
		}
	}
	Pillars->SetVisibility(!bPillars);

	// The galleries: a stair along the wall, a walkway on corbels with its balustrade, a door, and a light over it.
	for (const FAshenGallery& Each : Layout.Galleries)
	{
		const FVector Out(Each.ToWall.Y, Each.ToWall.X, 0.0), Base = CellLocation(Each.From.X, Each.From.Y);
		const float Yaw = (-Out).Rotation().Yaw - 90.f, High = FAshenFloorLayout::GalleryRise * CellSize;
		const FVector Size(Across, Across * GalleryDeep, Across);
		for (int32 Index = 0; Index <= Each.Last; ++Index)
		{
			const FVector At = Base + FVector(Each.Along.Y, Each.Along.X, 0.0) * CellSize * Index + Out * CellSize * 0.5;
			if (Index < 3)
			{
				Stone(Index == 0 ? TEXT("dk_vt_stair_1") : Index == 1 ? TEXT("dk_vt_stair_2") : TEXT("dk_vt_stair_3"), At + FVector(0.0, 0.0, Index == 2 ? High * 0.5f : 0.f), Yaw, Size);
				continue;
			}
			Stone(Index == 3 ? TEXT("dk_vt_gal_beg") : Index == Each.Last ? TEXT("dk_vt_gal_end") : TEXT("dk_vt_gal_a"), At + FVector(0.0, 0.0, High), Yaw, Size);
			if (Index == (4 + Each.Last) / 2)
			{
				Stone(TEXT("dk_vt_door_a"), At + FVector(0.0, 0.0, High), Yaw, FVector(Across * 1.05f, Across, Across * 1.05f));
				Glow(At - Out * 120.0 + FVector(0.0, 0.0, High + 190.f), FLinearColor(FMath::Lerp(FLinearColor(Zone.Torch), FLinearColor(1.f, 0.72f, 0.45f), 0.42f)).ToFColor(true), 26.f, 820.f);
			}
		}
	}
	for (const TPair<TPair<FString, int32>, AshenWild::FKind>& Each : Sown)
	{
		AshenWild::Plant(this, *Each.Key.Key, Each.Key.Value == 0 ? AshenWild::ESort::Bush : Each.Key.Value == 1 ? AshenWild::ESort::Low : AshenWild::ESort::Stone, Each.Value);
	}

	// A standing lantern under every torch light, except where the place lights itself.
	for (int32 Index = 0; Index < Layout.Rooms.Num(); ++Index)
	{
		const FAshenRoom& Room = Layout.Rooms[Index];
		TArray<FIntPoint> Posts = { FIntPoint(Room.X0 + 1, Room.Y0 + 1), FIntPoint(Room.X0 + Room.Width - 2, Room.Y0 + Room.Length - 2) };
		if (Index == Layout.Rooms.Num() - 1)
		{
			Posts.Append({ FIntPoint(Room.X0 + Room.Width - 2, Room.Y0 + 1), FIntPoint(Room.X0 + 1, Room.Y0 + Room.Length - 2) });
		}
		for (const FIntPoint& Post : Posts)
		{
			if (Layout.Get(Post.X, Post.Y) == EAshenCell::Floor)
			{
				PutAs(TEXT("Town"), TEXT("gt_lantern"), FTransform(FRotator(0.f, R(0, 360), 0.f), CellLocation(Post.X, Post.Y), FVector(1.05f)), FLinearColor::White, true);
			}
		}
	}
}

UStaticMeshComponent* AAshenFloor::AddModel(const TCHAR* Group, const TCHAR* Name, const FTransform& At, bool bSolid)
{
	UStaticMesh* Mesh = AshenModels::Pack(Group, Name);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Piece->ComponentTags.Add(TEXT("AshenStone"));
	Piece->SetStaticMesh(Mesh);
	Piece->SetupAttachment(RootComponent);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Piece->SetCanEverAffectNavigation(false);
	Piece->RegisterComponent();
	Piece->SetWorldTransform(At);
	return Piece;
}

UStaticMeshComponent* AAshenFloor::AddSwirl(const FVector& At, const FRotator& Turn, float Wide, float InSeed, bool bShown)
{
	UStaticMesh* Sheet = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Town/M_TownPortal.M_TownPortal"));
	if (!Sheet || !Paint)
	{
		return nullptr;
	}
	const FAshenZone Zone = ZoneHere();
	UStaticMeshComponent* Swirl = NewObject<UStaticMeshComponent>(this);
	Swirl->SetStaticMesh(Sheet);
	Swirl->SetupAttachment(RootComponent);
	Swirl->SetCollisionProfileName(TEXT("NoCollision"));
	Swirl->SetCastShadow(false);
	Swirl->RegisterComponent();
	Swirl->SetWorldLocationAndRotation(At, Turn);
	Swirl->SetWorldScale3D(FVector(Wide, Wide, 1.0));
	Swirl->SetVisibility(bShown);
	UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Paint, Swirl);
	Own->SetVectorParameterValue(TEXT("ColA"), Zone.Swirl);
	Own->SetVectorParameterValue(TEXT("ColB"), Zone.SwirlDeep);
	Own->SetVectorParameterValue(TEXT("ColC"), FMath::Lerp(Zone.Swirl, FLinearColor::White, 0.6f));
	Own->SetScalarParameterValue(TEXT("Seed"), InSeed);
	Swirl->SetMaterial(0, Own);
	return Swirl;
}

void AAshenFloor::RaiseGates()
{
	const FAshenZone Zone = ZoneHere();
	const FVector Far = GetStairsLocation(), Near = GetStartLocation() - FVector(CellSize * 2.6f, 0.f, 0.f);
	auto Tone = [](UStaticMeshComponent* Piece, const FLinearColor& Colour)
	{
		for (int32 Slot = 0; Piece && Slot < Piece->GetNumMaterials(); ++Slot)
		{
			FLinearColor Own;
			UMaterialInterface* Base = Piece->GetMaterial(Slot);
			if (Base && Base->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColorFactor")), Own))
			{
				UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base, Piece);
				Dyed->SetVectorParameterValue(TEXT("BaseColorFactor"), Own * Colour);
				// Old, but not so old that they have turned to hedges.
				Dyed->SetScalarParameterValue(TEXT("Moss"), 0.f);
				Piece->SetMaterial(Slot, Dyed);
			}
		}
	};
	for (const bool bFar : { true, false })
	{
		const FVector At = bFar ? Far : Near;
		const float Big = bFar ? 1.75f : 1.25f;
		FAshenRelicLook Look;
		Look.Stone = FLinearColor(FMath::Lerp(1.f, Zone.Stone.R, 0.7f), FMath::Lerp(1.f, Zone.Stone.G, 0.7f), FMath::Lerp(1.f, Zone.Stone.B, 0.7f));
		Look.Light = Zone.Swirl;
		Look.Deep = Zone.SwirlDeep;
		Look.Moss = Zone.IsForest() ? 1.f : Zone.Weather == FAshenZone::EWeather::Snow || Zone.Weather == FAshenZone::EWeather::Embers ? 0.f : 0.5f;
		if (bFar && FloorNumber % 10 == 9)
		{
			// The gate that leads toward a Guardian is the colour of blood.
			Look.Light = FLinearColor(1.f, 0.05f, 0.03f);
			Look.Deep = FLinearColor(0.16f, 0.f, 0.006f);
		}
		// One walks out of the near one, so it faces the way in.
		UAshenPortal* Made = UAshenPortal::Raise(this, FTransform(FRotator(0.f, bFar ? 0.f : 180.f, 0.f), At, FVector(bFar ? 0.92f : 0.7f)), Look, !bFar);
		if (bFar)
		{
			WayOut = Made;
		}
		for (const float Side : { -1.f, 1.f })
		{
			const FVector Foot = At + FVector(0.f, Side * (bFar ? 590.f : 440.f), 0.f);
			auto Nature = [&](const TCHAR* Name, const FVector& Off, float Size, float High)
			{
				const TCHAR* Group = FString(Name).StartsWith(TEXT("dk_")) ? TEXT("Dungeon") : FString(Name).StartsWith(TEXT("pr_")) ? TEXT("Nature") : FString(Name).StartsWith(TEXT("nt_")) ? TEXT("Wilds") : TEXT("Town");
				return AddModel(Group, Name, FTransform(FRotator(0.f, Side * 65.f, 0.f), Foot + Off, FVector(Size, Size, High)), false);
			};
			// Beside it, what the place itself is made of.
			if (FloorNumber % 10 == 0) { Tone(Nature(TEXT("gt_menhir"), FVector::ZeroVector, Big, Big * 1.2f), Zone.Stone); }
			else if (Wilds && Wilds->Lie != FAshenWild::ELie::Mire && Wilds->Lie != FAshenWild::ELie::Snow) { Tone(Nature(TEXT("gt_menhir"), FVector::ZeroVector, Big * 0.9f, Big * 1.3f), Zone.Stone); }
			else if (Zone.IsForest()) { Nature(TEXT("nt_trunk_a"), FVector(20.f, 0.f, 0.f), Big * 0.6f, Big * 0.56f); Nature(TEXT("pr_mush1"), FVector(-90.f, 0.f, 0.f), Big * 1.4f, Big * 1.4f); }
			else if (Zone.Walls == FAshenZone::EWall::Basalt) { Nature(TEXT("pr_basalt0"), FVector::ZeroVector, Big * 1.1f, Big * 3.4f); Nature(TEXT("pr_vent"), FVector(-110.f, 0.f, 0.f), Big, Big); }
			else if (Zone.Weather == FAshenZone::EWeather::Snow) { Tone(Nature(TEXT("nt_stone"), FVector::ZeroVector, Big * 1.3f, Big * 0.8f), FLinearColor(2.f, 2.3f, 2.8f)); }
			else if (Zone.Walls == FAshenZone::EWall::Rock) { Nature(TEXT("dk_cy_clus_a"), FVector::ZeroVector, Big * 2.6f, Big * 3.4f); Nature(TEXT("dk_cy_clus_b"), FVector(-100.f, 0.f, 0.f), Big * 1.4f, Big * 1.4f); }
			else if (FCString::Strstr(Zone.Name, TEXT("Flooded"))) { Nature(TEXT("gl_pcoral"), FVector::ZeroVector, Big, Big); }
			else { Tone(Nature(TEXT("dk_dr_statue_a"), FVector::ZeroVector, Big * 2.f, Big * 2.f), Zone.Stone); }
		}
	}
}

// ---- what can be found

void AAshenFloor::PlaceNodes()
{
	Nodes.Reset();
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || Layout.Rooms.Num() < 3)
	{
		return;
	}
	TArray<FVector> Taken;
	auto Spot = [&](FVector& Out, bool bByWall)
	{
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const FAshenRoom& Room = Layout.Rooms[FMath::RandRange(1, Layout.Rooms.Num() - 2)];
			const int32 X = Room.X0 + FMath::RandHelper(Room.Width), Y = Room.Y0 + FMath::RandHelper(Room.Length);
			if (Layout.Get(X, Y) != EAshenCell::Floor)
			{
				continue;
			}
			const bool bWall = Layout.Get(X + 1, Y) == EAshenCell::Wall || Layout.Get(X - 1, Y) == EAshenCell::Wall || Layout.Get(X, Y + 1) == EAshenCell::Wall || Layout.Get(X, Y - 1) == EAshenCell::Wall;
			const FVector At = CellLocation(X, Y);
			// The middle lanes are left clear for the fighting.
			if (Layout.IsKeptClear(X, Y) || (bByWall && !bWall) || Taken.ContainsByPredicate([&At](const FVector& Other) { return FVector::Dist2D(Other, At) < 330.0; }))
			{
				continue;
			}
			Out = At;
			Taken.Add(At);
			return true;
		}
		return false;
	};
	const int32 Best = FMath::Min(5, 1 + (FloorNumber - 1) / 8), BestFlower = FMath::Min(3, 1 + (FloorNumber - 1) / 12);
	auto Rank = [](int32 Top) { return FMath::FRand() < 0.35f ? FMath::Max(1, Top - 1) : Top; };
	auto Add = [&](int32 Kind, const FString& Sort, int32 Tier, const TCHAR* Group, const TCHAR* Model, float Size)
	{
		TArray<const FAshenMaterial*> Fits;
		for (const FAshenMaterial& Each : UAshenGame::Materials())
		{
			if ((Kind == 2 ? Each.Sort().StartsWith(TEXT("herb")) : Each.Sort() == Sort) && Each.Tier() == Tier)
			{
				Fits.Add(&Each);
			}
		}
		FVector At;
		if (Fits.IsEmpty() || !Spot(At, Kind != 2))
		{
			return;
		}
		const FAshenMaterial& What = *Fits[FMath::RandHelper(Fits.Num())];
		FNode& Node = Nodes.AddDefaulted_GetRef();
		Node.Kind = Kind;
		Node.At = At;
		Node.Gives = What.Key;
		Node.Rank = Tier;
		Node.Name = Kind == 0 ? FString(What.Name).Replace(TEXT(" Ingot"), TEXT(" vein")).Replace(TEXT(" Shard"), TEXT(" outcrop")) : FString(What.Name).Replace(TEXT(" Plank"), TEXT(" timber")).Replace(TEXT(" Stave"), TEXT(" stump"));
		const bool bBlue = What.Sort() == TEXT("herbmp");
		// Timber stands as a tree where trees can grow. In the halls and caves it is old beams and fallen logs.
		UStaticMeshComponent* Seen = Kind == 1 ? AshenWild::Timber(this, Tier, FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), At), !Wilds && !ZoneHere().IsForest()) : nullptr;
		Seen = Seen ? Seen : AddModel(Group, Kind == 2 ? (bBlue ? TEXT("gt_moonpetal") : TEXT("gt_ashbloom")) : Model, FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), At, FVector(Size)), false);
		Node.Seen = Seen;
		// Ore shows the metal it holds, in its own colour.
		if (Seen && Kind == 0)
		{
			const FLinearColor Colour(FColor::FromHex(What.Colour));
			for (int32 Slot = 2; Slot < Seen->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInterface* Base = Seen->GetMaterial(Slot))
				{
					UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Seen);
					Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour * 0.8f);
					Seen->SetMaterial(Slot, Own);
				}
			}
		}
		UPointLightComponent* Glint = NewObject<UPointLightComponent>(this);
		Glint->SetupAttachment(Seen ? static_cast<USceneComponent*>(Seen) : RootComponent.Get());
		Glint->IntensityUnits = ELightUnits::Candelas;
		Glint->Intensity = 2.6f;
		Glint->AttenuationRadius = 260.f;
		Glint->LightColor = FColor::FromHex(What.Colour);
		Glint->CastShadows = false;
		Glint->RegisterComponent();
		Glint->SetWorldLocation(At + FVector(0.f, 0.f, 90.f));
	};
	if (FloorNumber % 10 != 0)
	{
		const TCHAR* Timber[] = { TEXT("gv_ash"), TEXT("gv_oak"), TEXT("gv_yew"), TEXT("gv_iron"), TEXT("gv_ember") };
		for (int32 Count = FMath::RandRange(2, 4); Count > 0; --Count)
		{
			Add(0, TEXT("metal"), Rank(Best), TEXT("Items"), FMath::FRand() < 0.5f ? TEXT("gv_vein0") : TEXT("gv_vein1"), 1.f);
		}
		for (int32 Count = FMath::RandRange(2, 3); Count > 0; --Count)
		{
			const int32 Tier = Rank(Best);
			Add(1, TEXT("wood"), Tier, TEXT("Items"), Timber[Tier - 1], 1.f);
		}
		for (int32 Count = FMath::RandRange(3, 5); Count > 0; --Count)
		{
			Add(2, TEXT("herb"), Rank(BestFlower), TEXT("Items"), TEXT(""), 1.5f);
		}
	}
	int32 Lofts = Layout.Galleries.Num();
	for (int32 Count = FMath::Max(FMath::RandRange(1, 2), FMath::Min(Lofts, 2)); Count > 0; --Count)
	{
		// One worth the climb stands at the far end of a gallery, if there is a gallery.
		FVector At;
		const FAshenGallery* Loft = Lofts > 0 ? &Layout.Galleries[--Lofts] : nullptr;
		if (Loft)
		{
			const FIntPoint End = Loft->Cell(Loft->Last);
			At = CellLocation(End.X, End.Y) + FVector(Loft->ToWall.Y, Loft->ToWall.X, 0.0) * 6.0 + FVector(0.0, 0.0, FAshenFloorLayout::GalleryRise * CellSize);
		}
		if (Loft || Spot(At, true))
		{
			FNode& Chest = Nodes.AddDefaulted_GetRef();
			Chest.Kind = 4;
			Chest.At = At;
			Chest.Name = TEXT("Treasure chest");
			// Its lid opens toward the room.
			const FVector Toward = Loft ? FVector(-Loft->Along.Y, -Loft->Along.X, 0.0) : GetRoomLocation(1) - At;
			const float Throw = FMath::FRand();
			Chest.Fine = Throw < 0.12f ? 2 : Throw < 0.4f ? 1 : 0;
			Chest.Fine = Loft ? FMath::Max(Chest.Fine, 1) : Chest.Fine;
			static const TCHAR* Makes[] = { TEXT("wood"), TEXT("iron"), TEXT("gilt") };
			static const TCHAR* Called[] = { TEXT("Wooden chest"), TEXT("Iron-bound chest"), TEXT("Gilded chest") };
			Chest.Name = Called[Chest.Fine];
			const FTransform Stands(FRotator(0.f, FMath::RoundToFloat(Toward.Rotation().Yaw / 90.f) * 90.f - 90.f, 0.f), At, FVector(Loft ? 0.95f : 1.15f));
			auto Part = [&](const TCHAR* What, const FTransform& Where) -> UStaticMeshComponent*
			{
				const FString File = FString::Printf(TEXT("tr_%s_%s"), Makes[Chest.Fine], What);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), *File, *File, *File), nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh)
				{
					return nullptr;
				}
				UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
				Piece->CreationMethod = EComponentCreationMethod::UserConstructionScript;
				Piece->ComponentTags.Add(TEXT("AshenStone"));
				Piece->SetStaticMesh(Mesh);
				Piece->SetupAttachment(Chest.Seen.IsValid() ? Cast<USceneComponent>(Chest.Seen.Get()) : RootComponent.Get());
				Piece->SetMobility(EComponentMobility::Movable);
				Piece->SetCollisionProfileName(FCString::Strcmp(What, TEXT("body")) == 0 ? TEXT("BlockAll") : TEXT("NoCollision"));
				Piece->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
				Piece->SetCanEverAffectNavigation(false);
				Piece->RegisterComponent();
				if (Chest.Seen.IsValid()) { Piece->SetRelativeTransform(Where); } else { Piece->SetWorldTransform(Where); }
				if (UMaterialInstanceDynamic* Own = Piece->CreateDynamicMaterialInstance(0))
				{
					Own->SetVectorParameterValue(TEXT("Gem"), Chest.Fine == 2 ? FLinearColor(1.f, 0.16f, 0.10f) : FLinearColor(0.15f, 0.75f, 0.4f));
					Own->SetScalarParameterValue(TEXT("GemPower"), 1.3f);
				}
				return Piece;
			};
			Chest.Seen = Part(TEXT("body"), Stands);
			if (Chest.Seen.IsValid())
			{
				Part(TEXT("loot"), FTransform::Identity);
				// Hinged along the back edge.
				Chest.Lid = Part(TEXT("lid"), FTransform(FVector(0.0, -33.0, 54.0)));
			}
			else
			{
				Chest.Seen = AddModel(TEXT("Town"), TEXT("tr_chest"), Stands, false);
			}
		}
	}
	for (const FAshenQuest& Quest : Game->Hero().Quests)
	{
		FVector At;
		if (Quest.Kind == TEXT("rescue") && Quest.Floor == FloorNumber && Quest.Done < Quest.Need && Spot(At, true))
		{
			FNode& Lost = Nodes.AddDefaulted_GetRef();
			Lost.Kind = 3;
			Lost.At = At;
			Lost.Name = TEXT("The one who was lost");
			FActorSpawnParameters How;
			How.Owner = this;
			How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AAshenVillager* Who = GetWorld()->SpawnActor<AAshenVillager>(At, FRotator(0.f, 180.f, 0.f), How))
			{
				Who->Settle({ TEXT("hbm"), TEXT("hm2"), TEXT("hcm"), TEXT("aleathm"), TEXT("allegging"), TEXT("afboot"), TEXT("kshort"), TEXT("kcrop"), TEXT("kem2"), TEXT("kbshort2") }, FAshenPalette(TEXT("5a4a3a"), TEXT("3a2a1a"), TEXT("6a4a2a")), 1.f, TArray<FVector>(), 0.f, true, TEXT("Help..."));
				Lost.Who = Who;
			}
		}
	}
}

void AAshenFloor::PlacePads()
{
	Pads.Reset();
	// A pair of rune circles on some floors, from the second down: from an early room to a late one.
	if (FloorNumber < 2 || FloorNumber % 10 == 0 || FMath::FRand() < 0.5f || Layout.Rooms.Num() < 6)
	{
		return;
	}
	for (const int32 Room : { 1, Layout.Rooms.Num() - 2 })
	{
		const FVector At = GetRoomLocation(Room) + FVector(-CellSize * 2.f, 0.f, 3.f);
		if (UStaticMeshComponent* Ring = AddSwirl(At, FRotator::ZeroRotator, 1.9f, 11.f + Room, true))
		{
			if (UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0)))
			{
				Own->SetVectorParameterValue(TEXT("ColA"), FLinearColor(1.f, 0.45f, 0.1f));
				Own->SetVectorParameterValue(TEXT("ColB"), FLinearColor(0.3f, 0.08f, 0.01f));
			}
		}
		Pads.Add(At);
	}
}

int32 AAshenFloor::NodeAt(const FVector& At) const
{
	int32 Best = INDEX_NONE;
	double Nearest = 210.0;
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		const double Far = FVector::Dist2D(Nodes[Index].At, At);
		// Not through the boards of a gallery.
		if (!Nodes[Index].bTaken && Far < Nearest && FMath::Abs(Nodes[Index].At.Z + 90.0 - At.Z) < 190.0)
		{
			Nearest = Far;
			Best = Index;
		}
	}
	return Best;
}

FString AAshenFloor::CannotWork(const FNode& Node) const
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || Node.Kind > 2 || Game->ToolRank(Node.Kind) >= Node.Rank)
	{
		return FString();
	}
	const TCHAR* Tools[] = { TEXT("Pickaxe"), TEXT("Hatchet"), TEXT("Sickle") }, *Ranks[] = { TEXT(""), TEXT("Copper"), TEXT("Iron"), TEXT("Steel"), TEXT("Mithril"), TEXT("Starmetal") };
	return FString::Printf(TEXT("%s: needs a %s %s"), *Node.Name, Ranks[FMath::Clamp(Node.Rank, 1, 5)], Tools[Node.Kind]);
}

FString AAshenFloor::Prompt(const FVector& At) const
{
	if (const int32 Index = NodeAt(At); Index != INDEX_NONE)
	{
		const FNode& Node = Nodes[Index];
		const FString Why = CannotWork(Node);
		const TCHAR* Verbs[] = { TEXT("Mine the "), TEXT("Chop the "), TEXT("Pick the "), TEXT("Help "), TEXT("Open the ") };
		return Why.IsEmpty() ? Verbs[Node.Kind] + Node.Name.Left(1).ToLower() + Node.Name.Mid(1) : Why;
	}
	if (FVector::Dist2D(At, GetStartLocation() - FVector(CellSize * 2.6f, 0.f, 0.f)) < 330.0)
	{
		return TEXT("Go back to ") + AAshenTown::NameOf(UAshenGame::Get(this) ? UAshenGame::Get(this)->TownIndex() : 0);
	}
	if (bStairsOpen && FVector::Dist2D(At, GetStairsLocation()) < 420.0)
	{
		return FString();
	}
	return FString();
}

bool AAshenFloor::Use(const FVector& At)
{
	if (const int32 Index = NodeAt(At); Index != INDEX_NONE)
	{
		const FString Why = CannotWork(Nodes[Index]);
		if (!Why.IsEmpty())
		{
			Say(Why + TEXT(". The Cinder Forge betters your tools."));
			return false;
		}
		Working = Index;
		return true;
	}
	if (!Prompt(At).IsEmpty())
	{
		UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true);
	}
	return false;
}

float AAshenFloor::Gathered(float Seconds) const
{
	if (!Nodes.IsValidIndex(Working))
	{
		return 0.f;
	}
	const float Takes[] = { 2.4f, 2.2f, 1.2f, 0.8f, 0.6f };
	const FNode& Node = Nodes[Working];
	UAshenGame* Game = UAshenGame::Get(this);
	const int32 Over = Game && Node.Kind < 3 ? Game->ToolRank(Node.Kind) - Node.Rank : 0;
	return Seconds / (Takes[Node.Kind] * FMath::Max(0.55f, 1.f - 0.12f * Over));
}

int32 AAshenFloor::WorkKind(FString& Name, FName& Gives, int32& Rank) const
{
	if (!Nodes.IsValidIndex(Working))
	{
		return INDEX_NONE;
	}
	Name = Nodes[Working].Name;
	Gives = Nodes[Working].Gives;
	Rank = Nodes[Working].Rank;
	return Nodes[Working].Kind;
}

FString AAshenFloor::Reap()
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !Nodes.IsValidIndex(Working) || Nodes[Working].bTaken)
	{
		return FString();
	}
	FNode& Node = Nodes[Working];
	Node.bTaken = true;
	Working = INDEX_NONE;
	if (Node.Kind != 4 && Node.Seen.IsValid())
	{
		Node.Seen->DestroyComponent(true);
		if (Node.Kind == 1 && (Wilds || ZoneHere().IsForest()))
		{
			AddModel(TEXT("Wilds"), TEXT("nt_stump"), FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Node.At, FVector(0.6f)), false);
		}
	}
	FString Message;
	if (Node.Kind <= 2)
	{
		const int32 Over = FMath::Max(0, Game->ToolRank(Node.Kind) - Node.Rank);
		const int32 Count = FMath::RandRange(1, 2) + (FMath::FRand() < 0.3f * Over ? 1 : 0) + (Node.Kind == 2 ? 1 : 0);
		Game->Gain(Node.Gives, Count);
		Message = FString::Printf(TEXT("+%d %s"), Count, UAshenGame::MaterialOf(Node.Gives)->Name);
		const FString News = Game->QuestNews(TEXT("gather"), Node.Gives, Count);
		Message += News.IsEmpty() ? FString() : TEXT("   ") + News;
	}
	else if (Node.Kind == 3)
	{
		if (Node.Who.IsValid())
		{
			Node.Who->Destroy();
		}
		Message = TEXT("They light a recall stone and vanish to safety.   ") + Game->QuestNews(TEXT("rescue"), NAME_None);
	}
	else
	{
		static const float Rich[] = { 1.f, 1.7f, 3.f };
		const int32 Gold = FMath::RoundToInt(FMath::FRandRange(30.f, 60.f) * Rich[FMath::Clamp(Node.Fine, 0, 2)] * (1.f + 0.25f * (FloorNumber - 1)));
		AshenVoice::PlayAt(this, TEXT("door"), Node.At, 0.6f);
		AshenVoice::Play(this, TEXT("coin"), 0.7f);
		Game->Hero().Gold += Gold;
		Message = FString::Printf(TEXT("The chest holds %d Cinders"), Gold);
		if (Game->Hero().Bag.Num() < Game->BagSpace())
		{
			const FAshenItem Item = Game->MakeItem(FloorNumber, false, false, Node.Fine == 2 ? (FMath::FRand() < 0.2f ? 3 : 2) : Node.Fine == 1 ? (FMath::FRand() < 0.55f ? 2 : 1) : FMath::FRand() < 0.2f ? 2 : 1);
			Game->Note(Item);
			Game->Hero().Bag.Add(Item);
			Message += TEXT(" and ") + Item.Describe();
		}
		if (FMath::FRand() < 0.35f)
		{
			++Game->Hero().Potions.FindOrAdd(TEXT("hp"));
			Game->Note(TEXT("Stuff/Pot_hp"), TEXT("Health potion"), FLinearColor(1.f, .45f, .4f), TEXT("hp"));
			Message += TEXT(", and a health potion");
		}
	}
	Game->Save();
	return Message;
}

TArray<FVector> AAshenFloor::NodePlaces() const
{
	TArray<FVector> Out;
	for (const FNode& Node : Nodes)
	{
		if (!Node.bTaken)
		{
			Out.Add(Node.At);
		}
	}
	return Out;
}

TSharedPtr<FAshenChart> AAshenFloor::Chart() const
{
	constexpr int32 Wide = FAshenFloorLayout::SizeX, High = FAshenFloorLayout::SizeY;
	if (!Drawn_)
	{
		Drawn_ = MakeShared<FAshenChart>();
		const FAshenZone Zone = ZoneHere();
		// The zone's own ground, brought up to where it can be read.
		FLinearColor Earth = Zone.Ground;
		Earth *= 0.23f / FMath::Max(FMath::Max3(Earth.R, Earth.G, Earth.B), 0.01f);
		Drawn_->Lay(Wide, High, CellSize, FVector2D(0.0, -Wide * 0.5 * CellSize), FMath::Lerp(Earth, FLinearColor(0.2f, 0.165f, 0.12f), 0.4f), FMath::Lerp(Zone.Light, Zone.Seam, 0.35f) * 0.8f);
		for (int32 Y = 0; Y < High; ++Y)
		{
			for (int32 X = 0; X < Wide; ++X)
			{
				const EAshenCell Cell = Layout.Get(X, Y);
				using C = FAshenChart::ECell;
				Drawn_->Cells[Y * Wide + X] = Cell == EAshenCell::Wall ? C::Solid : Cell == EAshenCell::Pit ? C::Pit : Cell == EAshenCell::Pillar ? C::Pillar : Layout.IsStep(X, Y) ? C::Step : C::Ground;
				Drawn_->Lift[Y * Wide + X] = CellLocation(X, Y).Z;
			}
		}
	}
	for (const int32 Index : Seen_)
	{
		Drawn_->Reveal(Index);
	}
	Drawn_->Refresh();
	Drawn_->Marks.Reset();
	using M = FAshenChart::EMark;
	auto Mark = [this](const FVector& At, M What, const FString& Name, bool bAlways)
	{
		const int32 X = FMath::FloorToInt(At.Y / CellSize + Wide / 2), Y = FMath::FloorToInt(At.X / CellSize);
		if (bAlways || Seen_.Contains(Y * Wide + X))
		{
			Drawn_->Marks.Add({ FVector2D(At), What, Name });
		}
	};
	Mark(GetStartLocation(), M::Start, TEXT("Way in"), false);
	Mark(GetStairsLocation(), M::Gate, TEXT("The gate"), false);
	for (const FNode& Node : Nodes)
	{
		if (!Node.bTaken)
		{
			Mark(Node.At, M::Gather, FString(), Node.Kind == 3);
		}
	}
	for (const ACharacter* Monster : Monsters)
	{
		if (AshenCombat::IsAlive(Monster))
		{
			Mark(Monster->GetActorLocation(), Monster->FindComponentByClass<UAshenBossComponent>() ? M::Boss : M::Foe, FString(), false);
		}
	}
	return Drawn_;
}

// ---- what hangs in the air

void AAshenFloor::Weather(float DeltaSeconds)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	using EWeather = FAshenZone::EWeather;
	const FAshenZone Zone = ZoneHere();
	constexpr int32 Count = 130;
	constexpr double Reach = 900.0;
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
			const FLinearColor Colour = Zone.Weather == EWeather::Snow ? FLinearColor(0.8f, 0.9f, 1.f) : Zone.Weather == EWeather::Embers ? FLinearColor(1.f, 0.35f, 0.05f) : Zone.Weather == EWeather::Spores ? FLinearColor(0.6f, 1.f, 0.4f)
				: Zone.Weather == EWeather::Drips ? FLinearColor(0.4f, 0.75f, 1.f) : FLinearColor(0.8f, 0.65f, 0.45f);
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Colour);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour * 0.4f);
			Own->SetScalarParameterValue(TEXT("Power"), Zone.Weather == EWeather::Embers ? 14.f : Zone.Weather == EWeather::Dust ? 0.35f : Zone.Weather == EWeather::Snow ? 0.7f : 2.2f);
			Motes->SetMaterial(0, Own);
		}
		const FVector About = Camera->GetCameraLocation();
		TArray<FTransform> First;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			MotePlaces.Add(FVector4(About.X + FMath::FRandRange(-Reach, Reach), About.Y + FMath::FRandRange(-Reach, Reach), FMath::FRandRange(20.0, 620.0), FMath::FRandRange(0.0, 100.0)));
			First.Add(FTransform(FQuat::Identity, FVector(MotePlaces[Index]), FVector(0.01)));
		}
		Motes->AddInstances(First, false, true);
	}
	const FVector About = Camera->GetCameraLocation();
	const double Now = GetWorld()->GetTimeSeconds();
	const float Fall = Zone.Weather == EWeather::Snow ? -75.f : Zone.Weather == EWeather::Embers ? 65.f : Zone.Weather == EWeather::Drips ? -420.f : Zone.Weather == EWeather::Spores ? 9.f : -4.f;
	const float Size = Zone.Weather == EWeather::Snow ? 0.03f : Zone.Weather == EWeather::Embers ? 0.022f : Zone.Weather == EWeather::Drips ? 0.014f : 0.017f;
	const float Drift = Zone.Weather == EWeather::Drips ? 0.f : 26.f;
	TArray<FTransform> Placed;
	Placed.Reserve(Count);
	for (FVector4& Mote : MotePlaces)
	{
		Mote.X += DeltaSeconds * Drift * FMath::Sin(Now * 0.6 + Mote.W);
		Mote.Y += DeltaSeconds * Drift * FMath::Cos(Now * 0.5 + Mote.W * 1.7);
		Mote.Z += DeltaSeconds * Fall * (0.7 + 0.6 * FMath::Frac(Mote.W * 0.37));
		if (Mote.Z < 2.0 || Mote.Z > 640.0)
		{
			Mote.Z = Fall < 0.f ? 630.0 : 6.0;
		}
		// Those left behind come round again ahead.
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Off = Mote[Axis] - About[Axis];
			Mote[Axis] += Off > Reach ? -2.0 * Reach : Off < -Reach ? 2.0 * Reach : 0.0;
		}
		const float Twinkle = Zone.Weather == EWeather::Embers || Zone.Weather == EWeather::Spores ? 0.6f + 0.4f * FMath::Sin(Now * 3.0 + Mote.W * 5.0) : 1.f;
		Placed.Add(FTransform(FQuat::Identity, FVector(Mote.X, Mote.Y, Mote.Z), Zone.Weather == EWeather::Drips ? (Placed.Num() < 24 ? FVector(Size * 0.6f, Size * 0.6f, Size * 3.f) : FVector::ZeroVector) : FVector(Size * Twinkle)));
	}
	Motes->BatchUpdateInstancesTransforms(0, Placed, true, true, true);
}
