#include "AshenWild.h"

#include "AshenCombat.h"
#include "AshenFloor.h"
#include "AshenGrade.h"
#include "AshenModels.h"
#include "AshenZone.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

// The Wilds: swamp, moor, dunes and snow. The floor's own grid lies beneath, so ways, monsters and the chart work as they do
// indoors; what would be wall is water and mangroves, banks and thickets, cliffs, or drifts and pines.

namespace
{
	constexpr double Cell = 150.0;
	/** Centimetres to one unit of A.D, where a cell is forty across. */
	constexpr double Px = Cell / 40.0;
	constexpr int32 Margin = 14;
	constexpr int32 SX = FAshenFloorLayout::SizeX, SY = FAshenFloorLayout::SizeY;
	const FName Mine(TEXT("AshenStone"));

	UStaticMesh* Shape(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}

	UMaterialInterface* Paint(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Materials/%s.%s"), Name, Name));
	}
}

const FAshenWild* FAshenWild::Named(const FString& Key)
{
	static const FAshenWild All[] = {
		{ TEXT("swamp"), ELie::Mire, TEXT("The Drowned Mire"), TEXT("Black water on every side. Keep to the firm ground."), TEXT("2C3A3A"), TEXT("8A9A78"), TEXT("5C6A56"), TEXT("34443A"), TEXT("E8D8A0"),
			.50f, .34f, 3.4f, 2.4f, .75f, .075f, 0.05f, 450.f, { TEXT("4A4A30"), TEXT("525A34") }, TEXT("2E2A1C"), TEXT("5C6E34"), TEXT("8AD06A") },
		{ TEXT("moor"), ELie::Moor, TEXT("The Windswept Moor"), TEXT("Open sky, long grass, and nowhere to hide."), TEXT("4A78A8"), TEXT("C8D8DC"), TEXT("B4C4C4"), TEXT("7A9098"), TEXT("FFF4D0"),
			.62f, .55f, 5.4f, 2.1f, .55f, .085f, 0.010f, 2200.f, { TEXT("5C7A36"), TEXT("688440") }, TEXT("6A5A3A"), TEXT("86964A"), TEXT("9BE86A") },
		{ TEXT("dunes"), ELie::Dunes, TEXT("The Red Dunes"), TEXT("Red cliffs, hot sand and old bones."), TEXT("3A6AA0"), TEXT("F0D8A8"), TEXT("D0A27C"), TEXT("B88A68"), TEXT("FFF0C0"),
			.55f, .80f, 8.f, 2.8f, .15f, .10f, 0.009f, 2400.f, { TEXT("B87248"), TEXT("C27C50") }, TEXT("94552F"), TEXT("CC9060"), TEXT("FFD06A") },
		{ TEXT("snow"), ELie::Snow, TEXT("The Frozen Reach"), TEXT("Snow to the horizon. Something has been hunting here."), TEXT("5A7898"), TEXT("D8E4EE"), TEXT("C0D0DE"), TEXT("9AB0C4"), TEXT("FFEEDD"),
			.36f, .30f, 4.f, 2.0f, .8f, .12f, 0.015f, 1500.f, { TEXT("DCE6EE"), TEXT("E6EEF4") }, TEXT("A8BCCC"), TEXT("F4F8FC"), TEXT("8AD0FF") },
		{ TEXT("peak"), ELie::Snow, TEXT("Greyhorn Peak"), TEXT("The trail goes up, and up again. The gate stands at the very top."), TEXT("3A6AA8"), TEXT("CFE0F0"), TEXT("B8CCDE"), TEXT("8AA0B8"), TEXT("FFF0DC"),
			.48f, .38f, 5.6f, 2.2f, .45f, .17f, 0.006f, 4200.f, { TEXT("5C7A3A"), TEXT("6A8444") }, TEXT("6E675C"), TEXT("80904E"), TEXT("A8D8FF"), true } };
	for (const FAshenWild& Each : All)
	{
		if (Key == Each.Key)
		{
			return &Each;
		}
	}
	return nullptr;
}

const FAshenWild* FAshenWild::Of(int32 Floor)
{
	// The Guardians keep their halls.
	if (Floor < 1 || Floor % 10 == 0)
	{
		return nullptr;
	}
	int32 K = Floor;
	if (K > 29)
	{
		K = 21 + (K - 21) % 9;
		K += K % 10 == 0 ? 1 : 0;
	}
	static const TMap<int32, const TCHAR*> Places = { { 2, TEXT("moor") }, { 4, TEXT("peak") }, { 6, TEXT("swamp") }, { 8, TEXT("swamp") }, { 11, TEXT("snow") }, { 12, TEXT("dunes") }, { 16, TEXT("snow") },
		{ 18, TEXT("peak") }, { 22, TEXT("swamp") }, { 23, TEXT("dunes") }, { 26, TEXT("peak") }, { 28, TEXT("dunes") }, { 29, TEXT("snow") } };
	const TCHAR* const* Key = Places.Find(K);
	return Key ? Named(*Key) : nullptr;
}

double AshenWild::Noise(double X, double Z)
{
	auto At = [](int32 I, int32 J) { return ((uint32(I) * 374761393u ^ uint32(J) * 668265263u ^ 0x5bd1e995u) % 10007u) / 10007.0; };
	auto One = [&At](double U, double V)
	{
		const int32 I = FMath::FloorToInt32(U), J = FMath::FloorToInt32(V);
		const double F = U - I, G = V - J, A = F * F * (3.0 - 2.0 * F), B = G * G * (3.0 - 2.0 * G);
		return FMath::Lerp(FMath::Lerp(At(I, J), At(I + 1, J), A), FMath::Lerp(At(I, J + 1), At(I + 1, J + 1), A), B);
	};
	return One(X, Z) * .55 + One(X * 2.1 + 7, Z * 2.1 + 3) * .30 + One(X * 4.3 + 1, Z * 4.3 + 9) * .15;
}

UMaterialInstanceDynamic* AshenWild::Water(UObject* Outer, EWater Kind)
{
	UMaterialInterface* Base = Paint(TEXT("M_AshenWater"));
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Outer);
	struct FLook { FLinearColor Scatter, Absorb; float Wave, Speed, Froth, Scum; FLinearColor ScumTone; };
	static const FLook Looks[] = {
		{ FLinearColor(0.05f, 0.14f, 0.15f), FLinearColor(1.1f, 0.42f, 0.36f), 2.4f, 1.f, 0.06f, 0.f, FLinearColor(0.08f, 0.13f, 0.03f) },
		{ FLinearColor(0.10f, 0.13f, 0.05f), FLinearColor(3.4f, 2.6f, 4.2f), 1.3f, 0.45f, 0.f, 0.8f, FLinearColor(0.085f, 0.12f, 0.022f) },
		{ FLinearColor(0.05f, 0.11f, 0.13f), FLinearColor(1.9f, 0.95f, 0.8f), 2.8f, 1.1f, 0.08f, 0.f, FLinearColor(0.08f, 0.13f, 0.03f) },
		{ FLinearColor(0.05f, 0.24f, 0.22f), FLinearColor(1.5f, 0.45f, 0.42f), 1.8f, 0.8f, 0.08f, 0.f, FLinearColor(0.08f, 0.13f, 0.03f) },
		{ FLinearColor(1.4f, 2.4f, 3.f), FLinearColor(1.6f, 0.6f, 0.3f), 0.5f, 0.f, 0.f, 1.f, FLinearColor(0.68f, 0.76f, 0.85f) } };
	const FLook& Look = Looks[static_cast<int32>(Kind)];
	Own->SetVectorParameterValue(TEXT("Scatter"), Look.Scatter);
	Own->SetVectorParameterValue(TEXT("Absorb"), Look.Absorb);
	Own->SetVectorParameterValue(TEXT("ScumTone"), Look.ScumTone);
	Own->SetScalarParameterValue(TEXT("Wave"), Look.Wave);
	Own->SetScalarParameterValue(TEXT("Speed"), Look.Speed);
	Own->SetScalarParameterValue(TEXT("Froth"), Look.Froth);
	Own->SetScalarParameterValue(TEXT("Scum"), Look.Scum);
	if (Kind == EWater::Mire)
	{
		// Still, thick water: it gives back the sky, but never glares.
		Own->SetScalarParameterValue(TEXT("Dull"), 0.3f);
		Own->SetScalarParameterValue(TEXT("Shine"), 0.12f);
	}
	return Own;
}

UInstancedStaticMeshComponent* AshenWild::Plant(AActor* Owner, const TCHAR* Name, ESort Sort, const FKind& Kind)
{
	// What was put together from pieces has been grown anew, as one thing.
	static const TMap<FString, FString> Grown = { { TEXT("wd_oak_a"), TEXT("nt_oak_a") }, { TEXT("wd_oak_b"), TEXT("nt_oak_b") }, { TEXT("wd_pine_a"), TEXT("nt_pine_a") }, { TEXT("wd_pine_b"), TEXT("nt_pine_b") }, { TEXT("wd_pine_c"), TEXT("nt_pine_c") },
		{ TEXT("wd_mang_a"), TEXT("nt_mang_a") }, { TEXT("wd_mang_b"), TEXT("nt_mang_b") }, { TEXT("wd_mang_c"), TEXT("nt_mang_a") }, { TEXT("wd_dead_a"), TEXT("nt_dead_a") }, { TEXT("wd_dead_b"), TEXT("nt_dead_b") }, { TEXT("wd_bush_a"), TEXT("nt_bush_a") },
		{ TEXT("wd_bush_b"), TEXT("nt_bush_b") }, { TEXT("wd_fern_a"), TEXT("nt_fern_a") }, { TEXT("wd_fern_b"), TEXT("nt_fern_b") }, { TEXT("wd_grass"), TEXT("nt_grass") }, { TEXT("wd_tall"), TEXT("nt_tall") }, { TEXT("wd_rock_a"), TEXT("nt_rock_a") },
		{ TEXT("wd_rock_b"), TEXT("nt_rock_b") }, { TEXT("wd_rock_c"), TEXT("nt_rock_c") }, { TEXT("wd_cliff_a"), TEXT("nt_cliff_a") }, { TEXT("wd_cliff_b"), TEXT("nt_cliff_b") }, { TEXT("wd_cliff_c"), TEXT("nt_cliff_c") }, { TEXT("wd_stone"), TEXT("nt_stone") } };
	const FString* Anew = Grown.Find(Name);
	UStaticMesh* Mesh = Anew ? AshenModels::Pack(TEXT("Wilds"), **Anew) : nullptr;
	Mesh = Mesh ? Mesh : AshenModels::Pack(TEXT("Wilds"), Name);
	if (!Mesh || Kind.Places.IsEmpty())
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(Owner);
	Made->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	Made->ComponentTags.Add(Mine);
	Made->SetStaticMesh(Mesh);
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetupAttachment(Owner->GetRootComponent());
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetNumCustomDataFloats(6);
	const bool bLow = Sort == ESort::Low;
	Made->SetCastShadow(!bLow && Sort != ESort::Far);
	Made->bAffectDistanceFieldLighting = Sort == ESort::Cliff || Sort == ESort::Stone;
	if (bLow)
	{
		Made->SetCullDistances(4200, 5600);
	}
	else if (Sort == ESort::Bush)
	{
		Made->SetCullDistances(7500, 9500);
	}
	Made->SetWorldPositionOffsetDisableDistance(bLow ? 2200 : 3800);
	// Thousands of leaves are left out of the reckoning of bounced light, and their shadows are kept rather than drawn again with every breath of wind.
	const bool bHard = Sort == ESort::Cliff || Sort == ESort::Stone;
	Made->bAffectDynamicIndirectLighting = Sort == ESort::Cliff;
	Made->SetVisibleInRayTracing(Sort == ESort::Cliff);
	Made->ShadowCacheInvalidationBehavior = bHard ? EShadowCacheInvalidationBehavior::Auto : EShadowCacheInvalidationBehavior::Static;
	if (UMaterialInterface* Base = Made->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Made);
		Own->SetScalarParameterValue(TEXT("Bark"), Sort == ESort::Tree || Sort == ESort::Far ? 1.f : 0.f);
		// What comes between the camera and the hero thins out.
		Own->SetScalarParameterValue(TEXT("Near"), Sort == ESort::Tree ? 420.f : bLow ? 60.f : 200.f);
		Own->SetScalarParameterValue(TEXT("Wind"), bLow ? 9.f : 13.f);
		Own->SetScalarParameterValue(TEXT("Snow"), Kind.Snow);
		Own->SetScalarParameterValue(TEXT("Strata"), Sort == ESort::Cliff ? 1.f : 0.25f);
		// Leaves are cut into leaflets, and pine into needles.
		const FString Which(Name);
		Own->SetScalarParameterValue(TEXT("Cuts"), Which.StartsWith(TEXT("wd_pine")) ? 9.f : Which.StartsWith(TEXT("wd_oak")) || Which.StartsWith(TEXT("wd_mang")) || Which.StartsWith(TEXT("wd_bush")) ? 4.f : 0.f);
		Made->SetMaterial(0, Own);
	}
	Made->RegisterComponent();
	Made->AddInstances(Kind.Places, false, true);
	for (int32 Index = 0; Index < Kind.Places.Num(); ++Index)
	{
		const FLinearColor& A = Kind.First[Index];
		const FLinearColor& B = Kind.Second[Index];
		const float Values[] = { A.R, A.G, A.B, B.R, B.G, B.B };
		Made->SetCustomData(Index, MakeArrayView(Values), Index == Kind.Places.Num() - 1);
	}
	return Made;
}

UInstancedStaticMeshComponent* AshenWild::Timber(AActor* Owner, int32 Rank, const FTransform& At, bool bFelled)
{
	struct FWood { const TCHAR* Model; float Size; const TCHAR* Leaf; const TCHAR* Bark; };
	static const FWood Woods[] = { { TEXT("wd_oak_b"), .60f, TEXT("77A44E"), TEXT("A89C84") }, { TEXT("wd_oak_a"), .66f, TEXT("558234"), TEXT("6A4A30") }, { TEXT("wd_pine_b"), .62f, TEXT("3C603C"), TEXT("6A3626") },
		{ TEXT("wd_oak_b"), .64f, TEXT("4B7D7C"), TEXT("4A535C") }, { TEXT("wd_oak_a"), .62f, TEXT("E0702A"), TEXT("241C1A") } };
	const FWood& Wood = Woods[FMath::Clamp(Rank, 1, 5) - 1];
	FKind Kind;
	FTransform Place = At;
	Place.SetScale3D(FVector(Wood.Size));
	Kind.Places.Add(Place);
	Kind.First.Add(Seen(Wood.Leaf));
	Kind.Second.Add(Seen(Wood.Bark));
	if (bFelled)
	{
		// Indoors it is a log that lies where it was dragged.
		Kind.Places[0] = FTransform(FRotator(90.f, At.Rotator().Yaw, 0.f), At.GetLocation() + FVector(0.f, 0.f, 17.f), FVector(0.36f, 0.36f, 0.24f));
		return Plant(Owner, Rank % 2 ? TEXT("nt_trunk_a") : TEXT("nt_trunk_b"), ESort::Tree, Kind);
	}
	return Plant(Owner, Wood.Model, ESort::Tree, Kind);
}

UInstancedStaticMeshComponent* AshenWild::TownTree(AActor* Owner, const FString& Kind, const TArray<FTransform>& Places)
{
	struct FTree { const TCHAR* Starts; const TCHAR* Model[2]; float Size; const TCHAR* Leaf; const TCHAR* Bark; float Snow; };
	static const FTree Trees[] = {
		{ TEXT("oak"), { TEXT("nt_oak_a"), TEXT("nt_oak_c") }, 1.f, TEXT("5C8436"), TEXT("7A6248"), 0.f }, { TEXT("ball"), { TEXT("nt_round_a"), TEXT("nt_round_b") }, 1.f, TEXT("4E7C34"), TEXT("74604A"), 0.f },
		{ TEXT("linden"), { TEXT("nt_round_b"), TEXT("nt_oak_c") }, 1.1f, TEXT("74963C"), TEXT("80705A"), 0.f }, { TEXT("cherry"), { TEXT("nt_round_a"), TEXT("nt_round_b") }, .95f, TEXT("F0A8C0"), TEXT("5A3A34"), 0.f },
		{ TEXT("yew"), { TEXT("nt_pine_b"), TEXT("nt_pine_b") }, .8f, TEXT("34502E"), TEXT("6A3E2C"), 0.f }, { TEXT("dead"), { TEXT("nt_dead_a"), TEXT("nt_dead_b") }, 1.25f, TEXT("6A6458"), TEXT("6E665A"), 0.f },
		{ TEXT("fir"), { TEXT("nt_pine_a"), TEXT("nt_pine_c") }, .98f, TEXT("3E5C4A"), TEXT("5E4636"), .9f }, { TEXT("rowan"), { TEXT("nt_birch_a"), TEXT("nt_birch_a") }, .95f, TEXT("C8502C"), TEXT("C8C4BC"), .35f },
		{ TEXT("ember"), { TEXT("nt_oak_a"), TEXT("nt_oak_b") }, 1.05f, TEXT("D8481C"), TEXT("3A2A26"), 0.f }, { TEXT("cinder"), { TEXT("nt_round_b"), TEXT("nt_birch_a") }, 1.05f, TEXT("B02C1A"), TEXT("2E2422"), 0.f },
		{ TEXT("palm"), { TEXT("nt_palm_a"), TEXT("nt_palm_b") }, 1.05f, TEXT("5C8E3E"), TEXT("9A8462"), 0.f }, { TEXT("silver"), { TEXT("nt_birch_a"), TEXT("nt_round_b") }, 1.05f, TEXT("C4D0DC"), TEXT("E0DCD8"), 0.f },
		{ TEXT("astral"), { TEXT("nt_oak_c"), TEXT("nt_oak_c") }, 1.f, TEXT("A890E8"), TEXT("B8B0C8"), 0.f } };
	for (const FTree& Each : Trees)
	{
		if (!Kind.StartsWith(Each.Starts))
		{
			continue;
		}
		const int32 Which = FCString::Atoi(*Kind.Right(1)) % 2;
		FKind Made;
		Made.Snow = Each.Snow;
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			FTransform At = Places[Index];
			// No two are quite alike.
			const float Own = 0.92f + 0.16f * FMath::Frac(Index * 0.618f + Which * 0.37f);
			At.SetScale3D(At.GetScale3D() * Each.Size * FVector(Own, Own, Own * (0.95f + 0.1f * FMath::Frac(Index * 0.37f))));
			Made.Places.Add(At);
			Made.First.Add(Seen(Each.Leaf) * (0.88f + 0.24f * FMath::Frac(Index * 0.73f)));
			Made.Second.Add(Seen(Each.Bark));
		}
		return Plant(Owner, Each.Model[Which], ESort::Tree, Made);
	}
	return nullptr;
}

FAshenZone AAshenFloor::ZoneHere() const
{
	FAshenZone Zone = FAshenZone::Of(FloorNumber);
	if (Wilds)
	{
		using ELie = FAshenWild::ELie;
		Zone.Name = Wilds->Name;
		Zone.Under = Wilds->Words;
		Zone.Walls = Wilds->Lie == ELie::Mire ? FAshenZone::EWall::Forest : FAshenZone::EWall::Stone;
		Zone.Weather = Wilds->Lie == ELie::Mire ? FAshenZone::EWeather::Spores : Wilds->Lie == ELie::Snow ? FAshenZone::EWeather::Snow : FAshenZone::EWeather::Dust;
		Zone.Stone = Wilds->Lie == ELie::Dunes ? FLinearColor(1.5f, 0.95f, 0.65f) : Wilds->Lie == ELie::Snow ? FLinearColor(1.2f, 1.3f, 1.45f) : FLinearColor(0.95f, 1.f, 0.9f);
		Zone.Swirl = AshenWild::Seen(Wilds->Glow);
		Zone.SwirlDeep = Zone.Swirl * 0.18f;
	}
	return Zone;
}

void AAshenFloor::FindReach()
{
	// How many cells every place lies from open ground, with a margin round the whole.
	const int32 W = SX + Margin * 2, H = SY + Margin * 2;
	Away_.Init(255, W * H);
	TArray<int32> Next;
	for (int32 J = 0; J < SY; ++J)
	{
		for (int32 I = 0; I < SX; ++I)
		{
			if (Layout.Get(I, J) != EAshenCell::Wall)
			{
				const int32 K = (J + Margin) * W + I + Margin;
				Away_[K] = 0;
				Next.Add(K);
			}
		}
	}
	for (int32 At = 0; At < Next.Num(); ++At)
	{
		const int32 K = Next[At], I = K % W, J = K / W, D = Away_[K] + 1;
		for (int32 DJ = -1; DJ <= 1; ++DJ)
		{
			for (int32 DI = -1; DI <= 1; ++DI)
			{
				if (I + DI >= 0 && J + DJ >= 0 && I + DI < W && J + DJ < H && Away_[(J + DJ) * W + I + DI] > D)
				{
					Away_[(J + DJ) * W + I + DI] = D;
					Next.Add((J + DJ) * W + I + DI);
				}
			}
		}
	}
}

int32 AAshenFloor::ReachAt(int32 I, int32 J) const
{
	I += Margin;
	J += Margin;
	return I < 0 || J < 0 || I >= SX + Margin * 2 || J >= SY + Margin * 2 ? Margin : FMath::Min<int32>(Margin, Away_[J * (SX + Margin * 2) + I]);
}

double AAshenFloor::LandAt(int32 A, int32 B, double* Away) const
{
	// A corner of a lattice of half cells. Where it touches open ground the land is level.
	const int32 I = FMath::FloorToInt32(A / 2.0), J = FMath::FloorToInt32(B / 2.0);
	const int32 I0 = (A & 1) == 0 ? -1 : 0, J0 = (B & 1) == 0 ? -1 : 0;
	int32 Least = 99, Sum = 0, Count = 0;
	bool bPit = true;
	for (int32 DJ = J0; DJ <= 0; ++DJ)
	{
		for (int32 DI = I0; DI <= 0; ++DI)
		{
			const int32 D = ReachAt(I + DI, J + DJ);
			Least = FMath::Min(Least, D);
			Sum += D;
			++Count;
			bPit &= Layout.Get(I + DI, J + DJ) == EAshenCell::Pit;
		}
	}
	const double D = Least == 0 ? 0.0 : static_cast<double>(Sum) / Count - .5;
	if (Away)
	{
		*Away = D;
	}
	const double Hill = HillAt(A, B);
	if (bPit)
	{
		return Hill - 16.0;
	}
	if (D <= 0.0)
	{
		return Hill;
	}
	const double X = A * 20.0, Z = B * 20.0, N = AshenWild::Noise(X / 170, Z / 170), N2 = AshenWild::Noise(X / 46, Z / 46), E = FMath::Min(1.0, D);
	switch (Wilds->Lie)
	{
	case FAshenWild::ELie::Mire: return Hill + -11 * E + (N > .56 && D > 1.2 ? (N - .56) * 70 : 0) + N2 * 3 * E;
	case FAshenWild::ELie::Moor: return Hill + E * (5 + N2 * 9) + FMath::Max(0.0, D - 1) * (N * 13 - 2) + (D > 4 ? (D - 4) * N * 10 : 0);
	case FAshenWild::ELie::Dunes: return Hill + E * (3 + N2 * 6) + FMath::Max(0.0, D - 1) * (N * 11);
	default: return Hill + E * (6 + N2 * 10) + FMath::Max(0.0, D - 1) * (N * 12 + 2);
	}
}

double AAshenFloor::LandOver(double X, double Z) const
{
	const double A = X / 20.0, B = Z / 20.0;
	const int32 I = FMath::FloorToInt32(A), J = FMath::FloorToInt32(B);
	return FMath::Lerp(FMath::Lerp(LandAt(I, J), LandAt(I + 1, J), A - I), FMath::Lerp(LandAt(I, J + 1), LandAt(I + 1, J + 1), A - I), B - J);
}

namespace
{
	/** How far up the mountain goes, in A.D's units: some forty metres. */
	constexpr double Summit = 1120.0;
	constexpr int32 HW = (SX + Margin * 2) * 2 + 1, HH = (SY + Margin * 2) * 2 + 1;
}

double AAshenFloor::HillAt(int32 A, int32 B) const
{
	if (Hills_.IsEmpty())
	{
		return 0.0;
	}
	const int32 I = A + Margin * 2, J = B + Margin * 2, IC = FMath::Clamp(I, 0, HW - 1), JC = FMath::Clamp(J, 0, HH - 1);
	const double Out = FMath::Max(FMath::Abs(I - IC), FMath::Abs(J - JC)) * 20.0, High = Hills_[JC * HW + IC];
	// Past the margin the country settles back to the plain; a mountain does so faster.
	return High * FMath::Max(0.0, 1.0 - Out / (Wilds && Wilds->bPeak ? FMath::Max(High * 1.15, 1.0) : 900.0));
}

double AAshenFloor::HillOver(double X, double Z) const
{
	const double A = X / 20.0, B = Z / 20.0;
	const int32 I = FMath::FloorToInt32(A), J = FMath::FloorToInt32(B);
	return FMath::Lerp(FMath::Lerp(HillAt(I, J), HillAt(I + 1, J), A - I), FMath::Lerp(HillAt(I, J + 1), HillAt(I + 1, J + 1), A - I), B - J);
}

FName AAshenFloor::Footing(const FVector& Feet) const
{
	const double Per = CellSize / 40.0, X = Feet.Y / Per + FAshenFloorLayout::SizeX * 20.0, Z = Feet.X / Per;
	const double Up = HillOver(X, Z) / Crown_ + (AshenWild::Noise(X / 64 + 31, Z / 64) - .5) * .16 + (AshenWild::Noise(X / 19, Z / 19 + 50) - .5) * .08;
	return Up < .29 ? TEXT("grass") : Up < .56 ? TEXT("rock") : AshenWild::Noise(X / 90 + 7, Z / 90 + 3) > .56 ? TEXT("ice") : TEXT("snow");
}

void AAshenFloor::ShapeHills(int32 LayoutSeed)
{
	using ELie = FAshenWild::ELie;
	Hills_.Init(0.f, HW * HH);
	const double SeedX = LayoutSeed % 97 * 3.17, SeedZ = LayoutSeed % 89 * 2.71;
	auto At = [this](int32 A, int32 B) -> float& { return Hills_[(B + Margin * 2) * HW + A + Margin * 2]; };
	const int32 A0 = -Margin * 2, A1 = (SX + Margin) * 2, B0 = -Margin * 2, B1 = (SY + Margin) * 2;
	if (Wilds->bPeak)
	{
		// How far along the trail every cell of it is, walked from the foot.
		TArray<float> Far;
		Far.Init(-1.f, SX * SY);
		TArray<int32> Next = { Layout.Start.Y * SX + Layout.Start.X };
		Far[Next[0]] = 0.f;
		for (int32 Pass = 0; Pass < 6; ++Pass)
		{
			// Straight and slanting steps cost what they should after a few rounds.
			for (int32 Which = 0; Which < Next.Num(); ++Which)
			{
				const int32 K = Next[Which];
				for (int32 DJ = -1; DJ <= 1; ++DJ)
				{
					for (int32 DI = -1; DI <= 1; ++DI)
					{
						const int32 I = K % SX + DI, J = K / SX + DJ, To = J * SX + I;
						const float Cost = Far[K] + (DI && DJ ? 1.414f : 1.f);
						if ((DI || DJ) && I >= 0 && J >= 0 && I < SX && J < SY && Ways_.IsValidIndex(To) && Ways_[To] != EAshenCell::Wall && (Far[To] < 0.f || Cost < Far[To] - 0.01f))
						{
							const bool bNew = Far[To] < 0.f;
							Far[To] = Cost;
							if (bNew)
							{
								Next.Add(To);
							}
						}
					}
				}
			}
		}
		const FIntPoint End = Layout.StairsMin + FIntPoint(1, 1);
		const float Whole = FMath::Max(Far[End.Y * SX + End.X], 1.f);
		// Where they fight is nearly level; the trail between does the climbing.
		TArray<TPair<float, float>> Rests;
		for (const FAshenRoom& Room : Layout.Rooms)
		{
			const float Middle = FMath::Max(Far[Room.CenterY() * SX + Room.CenterX()], 0.f);
			Rests.Add({ Middle, FMath::Min(Room.Width, Room.Length) * 0.30f });
		}
		auto Climbed = [&](float Along)
		{
			float Lost = 0.f, All = 0.f;
			for (const TPair<float, float>& Rest : Rests)
			{
				Lost += FMath::Clamp(Along - (Rest.Key - Rest.Value), 0.f, Rest.Value * 2.f) * 0.7f;
				All += FMath::Clamp(Whole - (Rest.Key - Rest.Value), 0.f, Rest.Value * 2.f) * 0.7f;
			}
			return (Along - Lost) / FMath::Max(Whole - All, 1.f);
		};
		const int32 W = SX + Margin * 2, T = SY + Margin * 2;
		TArray<float> High;
		TArray<bool> Fixed;
		High.Init(0.f, W * T);
		Fixed.Init(false, W * T);
		TArray<int32> Edge;
		for (int32 J = 0; J < SY; ++J)
		{
			for (int32 I = 0; I < SX; ++I)
			{
				if (Far[J * SX + I] >= 0.f)
				{
					const int32 K = (J + Margin) * W + I + Margin;
					High[K] = FMath::Clamp(Climbed(Far[J * SX + I]), 0.f, 1.05f) * Summit;
					Fixed[K] = true;
					Edge.Add(K);
				}
			}
		}
		// Nowhere steeper than can be walked with ease: what comes after gives way.
		for (int32 Pass = 0; Pass < 80; ++Pass)
		{
			bool bMoved = false;
			for (const int32 K : Edge)
			{
				for (const int32 Step : { 1, -1, W, -W, W + 1, W - 1, -W + 1, -W - 1 })
				{
					const int32 From = K + Step;
					const float Most = From >= 0 && From < W * T && Fixed[From] ? High[From] + (FMath::Abs(Step) == 1 || FMath::Abs(Step) == W ? 19.f : 27.f) : MAX_flt;
					if (High[K] > Most + 0.01f)
					{
						High[K] = Most;
						bMoved = true;
					}
				}
			}
			if (!bMoved)
			{
				break;
			}
		}
		Crown_ = 1.f;
		for (const int32 K : Edge)
		{
			Crown_ = FMath::Max(Crown_, High[K]);
		}
		// The rest of the mountain takes its height from the trail nearest it, and is then let settle.
		TArray<bool> Known = Fixed;
		for (int32 Which = 0; Which < Edge.Num(); ++Which)
		{
			const int32 K = Edge[Which];
			for (const int32 Step : { 1, -1, W, -W })
			{
				const int32 To = K + Step;
				if (To >= 0 && To < W * T && !(Step == 1 && K % W == W - 1) && !(Step == -1 && K % W == 0) && !Known[To])
				{
					Known[To] = true;
					High[To] = High[K];
					Edge.Add(To);
				}
			}
		}
		for (int32 Pass = 0; Pass < 90; ++Pass)
		{
			for (int32 J = 0; J < T; ++J)
			{
				for (int32 I = 0; I < W; ++I)
				{
					const int32 K = J * W + I;
					// In the last rounds the trail itself is smoothed.
					if (!Fixed[K] || Pass > 84)
					{
						const float Mean = (High[J * W + FMath::Max(I - 1, 0)] + High[J * W + FMath::Min(I + 1, W - 1)] + High[FMath::Max(J - 1, 0) * W + I] + High[FMath::Min(J + 1, T - 1) * W + I]) / 4.f;
						High[K] = FMath::Lerp(High[K], Mean, Fixed[K] ? 0.5f : 0.9f);
					}
				}
			}
		}
		for (int32 B = B0; B <= B1; ++B)
		{
			for (int32 A = A0; A <= A1; ++A)
			{
				const double U = FMath::Clamp(A / 2.0 + Margin - 0.5, 0.0, W - 1.001), V = FMath::Clamp(B / 2.0 + Margin - 0.5, 0.0, T - 1.001);
				const int32 I = FMath::FloorToInt32(U), J = FMath::FloorToInt32(V);
				double Up = FMath::Lerp(FMath::Lerp(High[J * W + I], High[J * W + I + 1], U - I), FMath::Lerp(High[(J + 1) * W + I], High[(J + 1) * W + I + 1], U - I), V - J);
				// Off its shoulders the mountain falls away to the plain.
				const double Off = FMath::Max3(0.0, FMath::Max(-A, A - SX * 2) * 20.0, FMath::Max(-B, B - SY * 2) * 20.0);
				Up = FMath::Max(0.0, Up - Off * 1.05);
				At(A, B) = Up + (Off > 0.0 ? FMath::Min(Off / 200.0, 1.0) * (AshenWild::Noise(A / 5.0 + SeedX, B / 5.0) - 0.5) * 60.0 : 0.0);
			}
		}
	}
	else
	{
		for (int32 B = B0; B <= B1; ++B)
		{
			for (int32 A = A0; A <= A1; ++A)
			{
				const double X = A * 20.0 + SeedX * 40.0, Z = B * 20.0 + SeedZ * 40.0, N = AshenWild::Noise(X / 430.0, Z / 430.0), N2 = AshenWild::Noise(X / 190.0 + 9.0, Z / 190.0);
				double Up = 0.0;
				switch (Wilds->Lie)
				{
				case ELie::Moor: Up = N * 150.0 + N2 * 26.0; break;
				// Long ridges with a soft crest.
				case ELie::Dunes: Up = (1.0 - FMath::Abs(2.0 * AshenWild::Noise(X / 620.0, Z / 330.0) - 1.0)) * 95.0 + N2 * 34.0; break;
				case ELie::Snow: Up = N * 165.0 + N2 * 22.0; break;
				default:
				{
					// Only the firm ground swells here: black water lies level.
					const int32 I = FMath::FloorToInt32(A / 2.0), J = FMath::FloorToInt32(B / 2.0);
					bool bFirm = true;
					for (int32 DJ = -2; DJ <= 1; ++DJ)
					{
						for (int32 DI = -2; DI <= 1; ++DI)
						{
							bFirm &= Layout.Get(I + DI, J + DJ) != EAshenCell::Wall && Layout.Get(I + DI, J + DJ) != EAshenCell::Pit;
						}
					}
					Up = bFirm ? FMath::Max(0.0, N2 - 0.35) * 46.0 : 0.0;
				}
				}
				At(A, B) = Up;
			}
		}
	}
	// Level ground at the foot, and where the last of them waits.
	auto Even = [&](const FIntPoint& Cell_, double Round, double Soft)
	{
		const float Is = At(Cell_.X * 2 + 1, Cell_.Y * 2 + 1);
		for (int32 B = FMath::Max(B0, Cell_.Y * 2 - 40); B <= FMath::Min(B1, Cell_.Y * 2 + 40); ++B)
		{
			for (int32 A = FMath::Max(A0, Cell_.X * 2 - 40); A <= FMath::Min(A1, Cell_.X * 2 + 40); ++A)
			{
				const double Off = FVector2D(A - Cell_.X * 2 - 1, B - Cell_.Y * 2 - 1).Size() / 2.0;
				At(A, B) = FMath::Lerp(Is, At(A, B), FMath::SmoothStep(Round, Round + Soft, Off));
			}
		}
	};
	Even(Layout.Start, 3.5, 5.0);
	Even(FIntPoint(Layout.Rooms.Last().CenterX(), Layout.Rooms.Last().CenterY()), Wilds->bPeak ? 6.0 : 7.0, 5.0);
	Even(Layout.StairsMin + FIntPoint(1, 1), 2.5, 2.5);
	// Water lies level.
	for (int32 Y = 0; Y < SY; ++Y)
	{
		for (int32 X = 0; X < SX; ++X)
		{
			if (Layout.Get(X, Y) == EAshenCell::Pit && Layout.Get(X - 1, Y) != EAshenCell::Pit && Layout.Get(X, Y - 1) != EAshenCell::Pit)
			{
				Even(FIntPoint(X, Y), 2.6, 1.6);
			}
		}
	}
	// Nobody climbs what is too steep: what was only opened for room closes again there.
	const TArray<EAshenCell> Was = Layout.Cells;
	for (int32 Y = 2; Y < SY - 2; ++Y)
	{
		for (int32 X = 2; X < SX - 2; ++X)
		{
			const int32 K = Y * SX + X;
			const double Slant = FMath::Max(FMath::Abs(At(X * 2 + 2, Y * 2 + 1) - At(X * 2, Y * 2 + 1)), FMath::Abs(At(X * 2 + 1, Y * 2 + 2) - At(X * 2 + 1, Y * 2))) / 40.0;
			if (Slant > 0.72 && Was[K] == EAshenCell::Floor && Ways_[K] == EAshenCell::Wall)
			{
				Layout.Cells[K] = EAshenCell::Wall;
			}
		}
	}
}

void AAshenFloor::WidenPaths()
{
	// What monsters find their way by has to reach as high as the land does.
	UNavigationSystemV1* Ways = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	for (TActorIterator<ANavMeshBoundsVolume> Each(GetWorld()); Ways && Each; ++Each)
	{
		const FBox Is = Each->GetComponentsBoundingBox(true);
		const double Want = Wilds && Wilds->bPeak ? 11000.0 : 2600.0, Has = Is.GetSize().Z;
		if (Has < Want)
		{
			Each->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Each->SetActorScale3D(Each->GetActorScale3D() * FVector(1.0, 1.0, Want / FMath::Max(Has, 1.0)));
			Ways->OnNavigationBoundsUpdated(*Each);
		}
	}
}

void AAshenFloor::BuildWild(int32 LayoutSeed)
{
	using ELie = FAshenWild::ELie;
	const FAshenWild& Here = *Wilds;
	const ELie Lie = Here.Lie;
	Hills_.Reset();
	ShapeHills(LayoutSeed);
	FindReach();

	// Whatever a hall left behind, and its lights and finish, make way.
	TInlineComponentArray<USceneComponent*> Old(this);
	for (USceneComponent* Each : Old)
	{
		if (Each->ComponentHasTag(Mine) || Each->IsA<USkyLightComponent>() || Each->IsA<UPostProcessComponent>() || Each->IsA<UExponentialHeightFogComponent>())
		{
			Each->DestroyComponent();
		}
	}
	for (TActorIterator<ASkyLight> Other(GetWorld()); Other; ++Other)
	{
		Other->GetLightComponent()->SetVisibility(false);
	}
	Heights.Reset();
	const TArray<UInstancedStaticMeshComponent*> Unseen = { Floors, Walls, Pillars, PitBottoms, Stairs, Roofs };
	for (UInstancedStaticMeshComponent* Each : Unseen)
	{
		Each->SetVisibility(false);
	}
	auto Keep = [this](USceneComponent* Part)
	{
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->ComponentTags.Add(Mine);
		Part->SetupAttachment(RootComponent);
		if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Part))
		{
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
		}
	};

	// ---- what is walked on, and what may not be crossed
	const float Half = CellSize * 0.5f;
	for (int32 Y = 0; Y < SY; ++Y)
	{
		for (int32 X = 0; X < SX; ++X)
		{
			const EAshenCell Cell_ = Layout.Get(X, Y);
			const FVector Centre = CellLocation(X, Y), Low = Centre - FVector(Half, Half, 0.f), High = Centre + FVector(Half, Half, 0.f);
			if (Cell_ == EAshenCell::Wall ? ReachAt(X, Y) == 1 : Cell_ == EAshenCell::Pit)
			{
				// Cliffs stop everything; water, banks and thickets only stop feet.
				if (Lie == ELie::Dunes && Cell_ == EAshenCell::Wall)
				{
					AddBlock(Walls, Low - FVector(0.f, 0.f, 100.f), High + FVector(0.f, 0.f, 380.f));
				}
				else
				{
					AddBlock(Kerbs, Low - FVector(-14.f, -14.f, 160.f), High + FVector(-14.f, -14.f, 460.f));
				}
			}
			else if (Cell_ != EAshenCell::Wall)
			{
				if (Cell_ == EAshenCell::Pillar)
				{
					AddBlock(Pillars, Centre - FVector(48.f, 48.f, 60.f), Centre + FVector(48.f, 48.f, 260.f));
				}
			}
		}
	}

	// ---- the land
	const FLinearColor F0 = AshenWild::Seen(Here.Ground[0]), F1 = AshenWild::Seen(Here.Ground[1]), Dirt = AshenWild::Seen(Here.Dirt), Over = AshenWild::Seen(Here.Over);
	auto Tone = [&](double X, double Z, double H, double D)
	{
		const double N = AshenWild::Noise(X / 64 + 31, Z / 64), N2 = AshenWild::Noise(X / 19, Z / 19 + 50);
		FLinearColor C = FMath::Lerp(F0, F1, N2);
		C = FMath::Lerp(C, Over, FMath::Clamp(FMath::Max(0.0, N - .52) * 1.7, 0.0, 1.0));
		C = FMath::Lerp(C, Dirt, FMath::Clamp(FMath::Max(0.0, .46 - N) * (D > 0 ? 1.2 : 2.1), 0.0, 1.0));
		if (Lie == ELie::Mire && H < -1)
		{
			C = FMath::Lerp(C, FLinearColor(.012f, .016f, .009f), FMath::Min(1.0, -H / 8));
		}
		if (Here.bPeak)
		{
			// Grass at the foot, bare rock above it, and snow on the shoulders and the top.
			const double Up = H / Crown_ + (N - .5) * .16 + (N2 - .5) * .08;
			C = FMath::Lerp(C, AshenWild::Seen(TEXT("7E7C78")), FMath::SmoothStep(.20, .42, Up));
			C = FMath::Lerp(C, AshenWild::Seen(TEXT("EEF4FA")), FMath::SmoothStep(.46, .66, Up));
		}
		C *= .80 + .34 * N2;
		return FLinearColor(FMath::Sqrt(C.R), FMath::Sqrt(C.G), FMath::Sqrt(C.B), 1.f);
	};
	auto World = [](double X, double Z, double H) { return FVector(Z * Px, (X - SX * 20.0) * Px, H * Px); };
	UMaterialInstanceDynamic* Soil = nullptr;
	if (UMaterialInterface* Base = Paint(TEXT("M_WildGround")))
	{
		Soil = UMaterialInstanceDynamic::Create(Base, this);
		Soil->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Here.bPeak ? ELie::Moor : Lie));
		Soil->SetVectorParameterValue(TEXT("Earth"), Dirt);
		Soil->SetVectorParameterValue(TEXT("Stone"), AshenWild::Seen(Lie == ELie::Dunes ? TEXT("B87A4C") : Lie == ELie::Snow ? TEXT("8A94A2") : Lie == ELie::Mire ? TEXT("4A4E42") : TEXT("8C8C84")));
		Soil->SetScalarParameterValue(TEXT("Rocky"), Lie == ELie::Dunes ? 0.f : 0.55f);
	}
	auto Lay = [&](TFunctionRef<double(int32)> AtX, TFunctionRef<double(int32)> AtZ, int32 NX, int32 NZ, double Sink, bool bFar)
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> Spread;
		TArray<FLinearColor> Colours;
		TArray<int32> Faces;
		TArray<FProcMeshTangent> NoTangents;
		TArray<double> High;
		High.SetNumUninitialized(NX * NZ);
		for (int32 J = 0; J < NZ; ++J)
		{
			for (int32 I = 0; I < NX; ++I)
			{
				double D = 0.0;
				const double X = AtX(I), Z = AtZ(J);
				const double H = LandAt(FMath::RoundToInt32(X / 20.0), FMath::RoundToInt32(Z / 20.0), &D);
				// Far off the land is let rise and fall as it likes.
				const double Out = FMath::Max(FMath::Max(-X, X - SX * 40.0), FMath::Max(-Z, Z - SY * 40.0)) - Margin * 40.0;
				High[J * NX + I] = H - (bFar && Out < 60.0 ? Sink : 0.0) + (bFar && Out > 60.0 && Lie != ELie::Mire ? FMath::Min((Out - 60.0) / 1800.0, 1.0) * (AshenWild::Noise(X / 900 + 5, Z / 900) - .38) * 420.0 : 0.0);
				Points.Add(World(X, Z, High[J * NX + I]));
				Colours.Add(Tone(X, Z, H, D));
				Spread.Add(FVector2D(X, Z) / 100.0);
			}
		}
		for (int32 J = 0; J < NZ; ++J)
		{
			for (int32 I = 0; I < NX; ++I)
			{
				const int32 L = FMath::Max(I - 1, 0), R = FMath::Min(I + 1, NX - 1), U = FMath::Max(J - 1, 0), V = FMath::Min(J + 1, NZ - 1);
				Normals.Add(FVector(-(High[V * NX + I] - High[U * NX + I]) / (AtZ(V) - AtZ(U)), -(High[J * NX + R] - High[J * NX + L]) / (AtX(R) - AtX(L)), 1.0).GetSafeNormal());
			}
		}
		for (int32 J = 0; J < NZ - 1; ++J)
		{
			for (int32 I = 0; I < NX - 1; ++I)
			{
				// The coarse land is not laid under the fine.
				if (bFar && AtX(I) > -(Margin - 1) * 40.0 && AtX(I + 1) < (SX + Margin - 1) * 40.0 && AtZ(J) > -(Margin - 1) * 40.0 && AtZ(J + 1) < (SY + Margin - 1) * 40.0)
				{
					continue;
				}
				const int32 A = J * NX + I;
				Faces.Append({ A, A + 1, A + NX, A + 1, A + NX + 1, A + NX });
			}
		}
		UProceduralMeshComponent* Land = NewObject<UProceduralMeshComponent>(this);
		Keep(Land);
		Land->bUseAsyncCooking = bFar;
		Land->bUseComplexAsSimpleCollision = true;
		Land->SetCastShadow(!bFar);
		if (!bFar)
		{
			// What is seen is what is walked on.
			Land->SetCollisionProfileName(TEXT("BlockAll"));
			// Unreal 5.9 knows made ground again by its plain shapes and flags alone, never by its triangles, and hands every land
			// the first one's solid ground out of its store. A speck far below, unlike any other, tells them apart.
			TArray<FVector> Speck;
			for (int32 Corner = 0; Corner < 8; ++Corner)
			{
				Speck.Add(FVector(Corner & 1 ? 1.0 : 0.0, Corner & 2 ? 1.0 : 0.0, Corner & 4 ? 1.0 : 0.0) * FMath::FRandRange(20.0, 60.0) + FVector(0.0, 0.0, -30000.0));
			}
			Land->AddCollisionConvexMesh(Speck);
		}
		Land->RegisterComponent();
		Land->CreateMeshSection_LinearColor(0, Points, Faces, Normals, Spread, Colours, NoTangents, !bFar, false);
		if (!bFar)
		{
			// Only now is there anything to find a way over.
			Land->SetCanEverAffectNavigation(true);
		}
		Land->SetMaterial(0, Soil);
	};
	Lay([](int32 I) { return (I - Margin * 2) * 20.0; }, [](int32 J) { return (J - Margin * 2) * 20.0; }, (SX + Margin * 2) * 2 + 1, (SY + Margin * 2) * 2 + 1, 0.0, false);
	Lay([](int32 I) { return SX * 20.0 + (I - 60) * 200.0; }, [](int32 J) { return SY * 20.0 + (J - 60) * 200.0; }, 121, 121, 9.0, true);

	// ---- water
	UMaterialInterface* Wet = AshenWild::Water(this, Lie == ELie::Mire ? AshenWild::EWater::Mire : Lie == ELie::Moor ? AshenWild::EWater::Tarn : Lie == ELie::Dunes ? AshenWild::EWater::Oasis : AshenWild::EWater::Ice);
	auto Sheet = [&](const FVector& At, const FVector& Size)
	{
		UStaticMeshComponent* Water = NewObject<UStaticMeshComponent>(this);
		Keep(Water);
		Water->SetStaticMesh(Shape(TEXT("Plane")));
		Water->SetCastShadow(false);
		Water->SetMaterial(0, Wet);
		Water->RegisterComponent();
		Water->SetWorldLocation(At);
		Water->SetWorldScale3D(Size);
	};
	if (Lie == ELie::Mire)
	{
		Sheet(FVector(SY * Half, 0.f, -5.0 * Px), FVector(700.f, 700.f, 1.f));
	}
	else
	{
		// One sheet to each pool: its corner cell finds the rest.
		for (int32 Y = 0; Y < SY; ++Y)
		{
			for (int32 X = 0; X < SX; ++X)
			{
				if (Layout.Get(X, Y) == EAshenCell::Pit && Layout.Get(X - 1, Y) != EAshenCell::Pit && Layout.Get(X, Y - 1) != EAshenCell::Pit)
				{
					Sheet(CellLocation(X, Y) + FVector(Half, Half, -4.0 * Px), FVector(CellSize * 2.f / 100.f, CellSize * 2.f / 100.f, 1.f));
				}
			}
		}
	}

	Grow(LayoutSeed);
	Raise();
	WidenPaths();
}

void AAshenFloor::Grow(int32 LayoutSeed)
{
	using ELie = FAshenWild::ELie;
	using ESort = AshenWild::ESort;
	ELie Lie = Wilds->Lie;
	const bool bPeak = Wilds->bPeak;
	FRandomStream Random(LayoutSeed ^ 0x51ed270b);
	auto R = [&Random](double A, double B) { return A + Random.FRand() * (B - A); };
	auto Pick = [&Random](std::initializer_list<const TCHAR*> Names) { return *(Names.begin() + Random.RandHelper(Names.size())); };
	auto C = [&](const TCHAR* Code, double J) { return AshenWild::Seen(Code) * R(1.0 - J, 1.0 + J); };
	// Heights here are told from the lie of the hill, which is put under everything at the end.
	auto Over = [this](double X, double Z) { return LandOver(X, Z) - HillOver(X, Z); };
	auto World = [this](double X, double Z, double H) { return FVector(Z * Px, (X - SX * 20.0) * Px, (H + HillOver(X, Z)) * Px); };
	constexpr double J = .13;
	// Trees and cliffs stand taller here than in A.D, as the walls do.
	constexpr double Tall = 1.4;

	TMap<TPair<FString, uint8>, AshenWild::FKind> Kinds;
	auto Add = [&](const TCHAR* Name, ESort Sort, double X, double Z, double H, double Wide, double High, const FLinearColor& A, const FLinearColor& B)
	{
		AshenWild::FKind& Kind = Kinds.FindOrAdd({ FString(Name), static_cast<uint8>(Sort) });
		Kind.Places.Add(FTransform(FRotator(0.0, R(0, 360), 0.0), World(X, Z, H), FVector(Wide, Wide, High)));
		Kind.First.Add(A);
		Kind.Second.Add(B);
	};
	TArray<FVector2D> Trees;
	auto Free = [&](double X, double Z, double Apart) { return !Trees.ContainsByPredicate([&](const FVector2D& T) { return FVector2D::DistSquared(T, FVector2D(X, Z)) < Apart * Apart; }); };
	auto Tree = [&](double X, double Z, double H, double Size, ESort Sort = ESort::Tree)
	{
		Trees.Add(FVector2D(X, Z));
		const double V = Size * R(.85, 1.2) * Tall;
		switch (Lie)
		{
		case ELie::Mire:
			if (R(0, 1) < .80) Add(Pick({ TEXT("wd_mang_a"), TEXT("wd_mang_b"), TEXT("wd_mang_c") }), Sort, X, Z, H, V, V * R(.9, 1.15), C(Pick({ TEXT("5A7436"), TEXT("4C6632"), TEXT("6A7840") }), J), C(TEXT("5C4C3A"), J));
			else Add(Pick({ TEXT("wd_dead_a"), TEXT("wd_dead_b") }), Sort, X, Z, H, V, V, C(TEXT("8A7E6A"), J), C(TEXT("4A5A30"), J));
			break;
		case ELie::Moor:
			Add(Pick({ TEXT("wd_oak_a"), TEXT("wd_oak_b") }), Sort, X, Z, H, V, V, C(Pick({ TEXT("587A38"), TEXT("66823C"), TEXT("767E38"), TEXT("4C6E30") }), J), C(TEXT("6A543C"), J));
			break;
		case ELie::Snow:
			Add(Pick({ TEXT("wd_pine_a"), TEXT("wd_pine_b"), TEXT("wd_pine_c") }), Sort, X, Z, H, V, V * R(1.0, 1.25), C(Pick({ TEXT("3A5A4A"), TEXT("34503E"), TEXT("446454") }), J), FLinearColor(.62f, .70f, .80f));
			break;
		default:
			Add(TEXT("wd_cact"), Sort, X, Z, H, V * .8, V * R(.7, 1), C(TEXT("6A8A4A"), J), C(TEXT("E8DCB0"), .05));
		}
	};
	auto Rock = [&](double X, double Z, double H, double Size)
	{
		const TCHAR* Body = Lie == ELie::Mire ? TEXT("5A5E50") : Lie == ELie::Moor ? TEXT("8C8C84") : Lie == ELie::Dunes ? TEXT("B87A4C") : TEXT("8A94A2");
		const TCHAR* Top = Lie == ELie::Mire ? TEXT("5C7A34") : Lie == ELie::Moor ? TEXT("7A8A4A") : Lie == ELie::Dunes ? TEXT("D8A874") : TEXT("EEF4FA");
		Add(Pick({ TEXT("wd_rock_a"), TEXT("wd_rock_b"), TEXT("wd_rock_c") }), ESort::Stone, X, Z, H, Size, Size * R(.7, 1.2), C(Body, J), C(Top, .06));
	};
	auto Cliff = [&](double X, double Z, double H, double Wide, double High, ESort Sort = ESort::Cliff)
	{
		Add(Pick({ TEXT("wd_cliff_a"), TEXT("wd_cliff_b"), TEXT("wd_cliff_c") }), Sort, X, Z, H - 6, Wide, High * Tall, C(Pick({ TEXT("C07848"), TEXT("B46A40"), TEXT("CC8856") }), .08), C(TEXT("DCA874"), .06));
	};
	auto Grass = [&](double X, double Z, double H, double Wide, double High) { Add(TEXT("wd_grass"), ESort::Low, X, Z, H, Wide, High, C(Lie == ELie::Mire ? Pick({ TEXT("4E6830"), TEXT("5E7434"), TEXT("6A723C") }) : Pick({ TEXT("66823A"), TEXT("748C40"), TEXT("587434") }), J), C(TEXT("E8D890"), J)); };
	auto Long = [&](double X, double Z, double H, double Wide, double High) { Add(TEXT("wd_tall"), ESort::Low, X, Z, H, Wide, High, C(Pick({ TEXT("A89C54"), TEXT("8C9A48"), TEXT("98A04C") }), J), C(Pick({ TEXT("C8B478"), TEXT("B06A9A"), TEXT("D8C060") }), J)); };
	auto Reed = [&](double X, double Z, double H, double Wide, double High) { Add(TEXT("wd_reed"), ESort::Low, X, Z, H, Wide, High, C(Pick({ TEXT("6E8240"), TEXT("80904A"), TEXT("74863F") }), J), C(TEXT("5A3A20"), J)); };
	auto Lily = [&](double X, double Z) { Add(TEXT("wd_lily"), ESort::Low, X, Z, -4.6, R(.7, 1.2), 1, C(TEXT("5A8A3A"), J), C(TEXT("F0C8D8"), .05)); };
	auto Fern = [&](double X, double Z, double H, double Size) { Add(Pick({ TEXT("wd_fern_a"), TEXT("wd_fern_b") }), ESort::Low, X, Z, H, Size, Size * R(.8, 1.2), C(Pick({ TEXT("5C7A34"), TEXT("4E7A32"), TEXT("7A8440") }), J), C(TEXT("6A5A34"), J)); };
	auto Prop = [&](const TCHAR* Group, const TCHAR* Name, double X, double Z, double H, const FRotator& Turn, const FVector& Size) { AddModel(Group, Name, FTransform(Turn, World(X, Z, H), Size), false); };

	for (int32 Y = -Margin; Y < SY + Margin; ++Y)
	{
		for (int32 X_ = -Margin; X_ < SX + Margin; ++X_)
		{
			const int32 D = ReachAt(X_, Y);
			if (D > 13)
			{
				continue;
			}
			const double I0 = X_ * 40.0, K0 = Y * 40.0, X = I0 + R(8, 32), Z = K0 + R(8, 32);
			const EAshenCell Is = Layout.Get(X_, Y);
			const double Rung = bPeak ? HillOver(X, Z) / Crown_ : 0.0;
			Lie = !bPeak ? Wilds->Lie : Rung < .30 + R(-.05, .05) ? ELie::Moor : ELie::Snow;
			auto In = [&]() { return I0 + R(2, 38); };
			auto Down = [&]() { return K0 + R(2, 38); };
			if (Is == EAshenCell::Pit)
			{
				if ((Lie == ELie::Mire || Lie == ELie::Moor) && R(0, 1) < .5) Lily(X, Z);
				if (Lie != ELie::Snow) for (int32 N = 0; N < 2; ++N) if (R(0, 1) < .5) Reed(R(0, 1) < .5 ? I0 + R(2, 8) : I0 + R(32, 38), Down(), -5, R(.6, .9), R(.5, .9));
				if (R(0, 1) < .6) Rock(R(0, 1) < .5 ? I0 + 3 : I0 + 37, Down(), -5, R(.15, .4));
				continue;
			}
			if (Is != EAshenCell::Wall)
			{
				// The way itself: low growth only, thicker toward its edges.
				const bool bEdge = ReachAt(X_ + 1, Y) > 0 || ReachAt(X_ - 1, Y) > 0 || ReachAt(X_, Y + 1) > 0 || ReachAt(X_, Y - 1) > 0;
				const double Q = bEdge ? 2.4 : .8;
				if (Lie == ELie::Mire)
				{
					for (int32 N = 0; N < 3 * Q; ++N) { if (R(0, 1) < .8) Grass(In(), Down(), 0, R(.4, .9), R(.35, .85)); else Fern(In(), Down(), 0, R(.4, .8)); }
					if (bEdge && AshenWild::Noise(X / 90, Z / 90) > .56 && R(0, 1) < .5) Reed(X, Z, 0, R(.5, .8), R(.5, .8));
					if (R(0, 1) < .04 * Q) Rock(X, Z, -1, R(.12, .3));
				}
				else if (Lie == ELie::Moor)
				{
					for (int32 N = 0; N < 6 * Q; ++N) Grass(In(), Down(), 0, R(.6, 1.3), R(.6, 1.3));
					if (bEdge && R(0, 1) < .7) Long(X, Z, 0, R(.6, .9), R(.5, .8));
					if (R(0, 1) < .12) Add(TEXT("wd_tall"), ESort::Low, In(), Down(), 0, .45, .4, C(TEXT("6A8C3A"), J), C(Pick({ TEXT("F0E060"), TEXT("F08AB0"), TEXT("FFFFFF"), TEXT("B08AFF") }), .05));
					if (R(0, 1) < .05) Rock(X, Z, -1, R(.15, .35));
				}
				else if (Lie == ELie::Dunes)
				{
					if (R(0, 1) < .13 * Q) Add(TEXT("wd_dry"), ESort::Low, X, Z, 0, R(.4, .8), R(.4, .8), C(TEXT("A8885A"), J), C(TEXT("8A6A40"), J));
					if (R(0, 1) < .10 * Q) Rock(In(), Down(), -1, R(.08, .35));
					if (R(0, 1) < .012) Prop(TEXT("Dungeon"), Pick({ TEXT("dk_dr_bones_a"), TEXT("dk_dr_bones_b") }), X, Z, 0, FRotator(0, R(0, 360), 0), FVector(R(1.2, 2.2)));
				}
				else
				{
					if (R(0, 1) < .08 * Q) Rock(X, Z, -1, R(.12, .4));
					if (R(0, 1) < .12 * Q) Add(TEXT("wd_dry"), ESort::Low, In(), Down(), 0, R(.4, .7), R(.4, .7), C(TEXT("7A7468"), J), C(TEXT("EEF4FA"), .03));
				}
				if (Is == EAshenCell::Pillar)
				{
					// What the layout stands about for cover.
					const double CX = I0 + 20, CZ = K0 + 20;
					if (Lie == ELie::Dunes) Cliff(CX, CZ, 0, .62, R(1.2, 2.0));
					else if (Lie == ELie::Moor && R(0, 1) < .45) Add(TEXT("wd_stone"), ESort::Stone, CX, CZ, -4, 1.3, R(1.2, 1.7), C(TEXT("8C8C84"), J), C(TEXT("7A8A4A"), J));
					else Tree(CX, CZ, Lie == ELie::Mire ? -22 : -3, .85);
				}
				continue;
			}
			const double H = Over(X, Z);
			if (bPeak && Lie == ELie::Snow && D < 7 && R(0, 1) < (D == 1 ? .30 : .22))
			{
				// Crags, grey below and white above.
				Add(Pick({ TEXT("wd_cliff_a"), TEXT("wd_cliff_b"), TEXT("wd_cliff_c") }), ESort::Cliff, X, Z, H - 14, R(.7, 1.3), R(.45, 1.15) * Tall, C(Pick({ TEXT("7C8088"), TEXT("6E7480"), TEXT("8A8C90") }), .08), Rung > .5 ? C(TEXT("EEF4FA"), .04) : C(TEXT("7E8468"), .1));
				continue;
			}
			if (Lie == ELie::Mire)
			{
				if (D == 1)
				{
					if (R(0, 1) < .24 && Free(X, Z, 60)) Tree(X, Z, -9, R(.75, 1.05));
					// Reeds stand in clumps, with black water open between them.
					if (AshenWild::Noise(X / 90, Z / 90) > .62) for (int32 N = 0; N < 3; ++N) Reed(In(), Down(), -8, R(.7, 1.1), R(.55, 1.0));
					else if (R(0, 1) < .5) Lily(X, Z);
					if (R(0, 1) < .16) Add(TEXT("wd_bush_a"), ESort::Bush, X, Z, -6, R(.8, 1.2), R(.8, 1.2), C(TEXT("5A7434"), J), C(TEXT("4A3A28"), J));
					if (R(0, 1) < .05) Prop(TEXT("Nature"), Pick({ TEXT("pr_trunk0"), TEXT("pr_trunk1") }), X, Z, -4, FRotator(R(78, 92), R(0, 360), 0), FVector(R(.7, 1.1), R(.7, 1.1), R(2.4, 4.0)));
					if (R(0, 1) < .10) Prop(TEXT("Nature"), Pick({ TEXT("pr_mush0"), TEXT("pr_mush1") }), In(), Down(), -5, FRotator(0, R(0, 360), 0), FVector(R(.8, 1.6)));
				}
				else
				{
					if (R(0, 1) < (D < 5 ? .22 : .2) && Free(X, Z, 62)) Tree(X, Z, -9, R(.85, 1.35), D > 6 ? ESort::Far : ESort::Tree);
					if (AshenWild::Noise(X / 90, Z / 90) > .62 && D < 7) Reed(X + 9, Z - 7, -8, R(.8, 1.3), R(.8, 1.3));
					if (R(0, 1) < .4 && D < 6) Lily(X - 8, Z + 6);
				}
			}
			else if (Lie == ELie::Moor)
			{
				if (D == 1)
				{
					const double Q = R(0, 1);
					if (Q < .34) Rock(X, Z, H - 3, R(.7, 1.25));
					else if (Q < .70) Add(Pick({ TEXT("wd_bush_a"), TEXT("wd_bush_b") }), ESort::Bush, X, Z, H - 2, R(1, 1.6), R(1, 1.6), C(Pick({ TEXT("5A7C34"), TEXT("7A7C3A"), TEXT("8A6A7C") }), J), C(TEXT("5A4632"), J));
					else if (Q < .77 && Free(X, Z, 110)) Tree(X, Z, H - 4, R(.7, .95));
					else if (Q < .88) Add(TEXT("wd_stone"), ESort::Stone, X, Z, H - 4, R(1, 1.3), R(1, 1.6), C(TEXT("8C8C84"), J), C(TEXT("7A8A4A"), J));
					for (int32 N = 0; N < 4; ++N) { const double A = In(), B = Down(); Long(A, B, Over(A, B), R(.8, 1.2), R(.7, 1.2)); }
					if (R(0, 1) < .5) Fern(X + 6, Z - 6, Over(X + 6, Z - 6), R(.7, 1.2));
				}
				else
				{
					if (R(0, 1) < (D < 4 ? .06 : .05) && Free(X, Z, 120)) Tree(X, Z, H - 4, R(.8, 1.25), D > 7 ? ESort::Far : ESort::Tree);
					else if (R(0, 1) < .10) Rock(X, Z, H - 3, R(.4, 1.3));
					else if (R(0, 1) < .12) Add(Pick({ TEXT("wd_bush_a"), TEXT("wd_bush_b") }), ESort::Bush, X, Z, H - 2, R(1, 1.7), R(.8, 1.4), C(Pick({ TEXT("5A7C34"), TEXT("7A7C3A"), TEXT("8A6A7C") }), J), C(TEXT("5A4632"), J));
					if (D < 8) for (int32 N = 0; N < (D < 5 ? 5 : 2); ++N) { const double A = In(), B = Down(); if (N & 1) Grass(A, B, Over(A, B), R(1.2, 2), R(1, 1.7)); else Long(A, B, Over(A, B) - 1, R(.9, 1.4), R(.7, 1.2)); }
				}
			}
			else if (Lie == ELie::Dunes)
			{
				if (D == 1) { Cliff(I0 + 20 + R(-5, 5), K0 + 20 + R(-5, 5), 0, R(.78, 1.0), R(.9, 1.9)); if (R(0, 1) < .35) Rock(In(), Down(), 0, R(.3, .8)); }
				else if (D < 4) { if (R(0, 1) < .62) Cliff(X, Z, H, R(.9, 1.5), R(1.6, 3.4)); }
				else if (R(0, 1) < .13) Cliff(X, Z, H, R(1.3, 2.6), R(2.4, 5.6));
				else if (R(0, 1) < .04) Tree(X, Z, H, 1);
			}
			else
			{
				if (D == 1)
				{
					const double Q = R(0, 1);
					if (Q < .46 && Free(X, Z, 38)) Tree(X, Z, H - 4, R(.62, .92));
					else if (Q < .86) Rock(X, Z, H - 4, R(.8, 1.4));
					if (R(0, 1) < .4) Add(TEXT("wd_bush_a"), ESort::Bush, X + 8, Z - 8, H - 3, R(.9, 1.3), R(.7, 1), FLinearColor(.62f, .70f, .82f), C(TEXT("5A4A3C"), J));
				}
				else if (R(0, 1) < (D < 5 ? .36 : .24) && Free(X, Z, 46)) Tree(X, Z, H - 4, R(.8, 1.25), D > 6 ? ESort::Far : ESort::Tree);
				else if (R(0, 1) < .10) Rock(X, Z, H - 4, R(.7, 1.6));
			}
		}
	}
	// Beyond all that, the country goes on: bigger shapes, further apart, that throw no shadow.
	Lie = Wilds->Lie;
	const int32 Many = Lie == ELie::Dunes ? 110 : Lie == ELie::Moor ? 150 : 420;
	for (int32 N = 0; N < Many; ++N)
	{
		const double Angle = R(0, UE_DOUBLE_TWO_PI), Out = (Margin + 1) * 40.0 + FMath::Square(R(0, 1)) * 2600.0;
		const double CX = SX * 20.0, CZ = SY * 20.0, DX = FMath::Cos(Angle), DZ = FMath::Sin(Angle);
		// Out from the edge of the ground already planted, whichever side that is.
		const double Edge = FMath::Min(CX / FMath::Max(FMath::Abs(DX), 1e-3), CZ / FMath::Max(FMath::Abs(DZ), 1e-3)) + Out;
		const double X = CX + DX * Edge, Z = CZ + DZ * Edge;
		const double Rise = Lie == ELie::Mire ? -9.0 : Over(X, Z) - 8.0 + FMath::Clamp((Out - Margin * 40.0 - 60.0) / 1800.0, 0.0, 1.0) * (AshenWild::Noise(X / 900 + 5, Z / 900) - .38) * 420.0;
		if (Lie == ELie::Dunes) Cliff(X, Z, Rise - 10, R(3, 8), R(5, 13), ESort::Far);
		else Tree(X, Z, Rise, R(1.1, 1.9), ESort::Far);
	}
	for (const TPair<TPair<FString, uint8>, AshenWild::FKind>& Each : Kinds)
	{
		AshenWild::Plant(this, *Each.Key.Key, static_cast<ESort>(Each.Key.Value), Each.Value);
	}
}

void AAshenFloor::Raise()
{
	const FAshenWild& Here = *Wilds;
	const float Turn = Here.SunTurn * 360.f, High = FMath::RadiansToDegrees(FMath::Asin(Here.SunHigh));
	const FRotator Way(-High, Turn + 180.f, 0.f);
	auto Keep = [this](USceneComponent* Part)
	{
		Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Part->ComponentTags.Add(Mine);
		Part->SetupAttachment(RootComponent);
	};
	UStaticMeshComponent* Sky = NewObject<UStaticMeshComponent>(this);
	Keep(Sky);
	Sky->SetStaticMesh(Shape(TEXT("Sphere")));
	Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sky->SetCanEverAffectNavigation(false);
	Sky->SetCastShadow(false);
	Sky->bAffectDynamicIndirectLighting = false;
	Sky->bAffectDistanceFieldLighting = false;
	Sky->RegisterComponent();
	Sky->SetRelativeScale3D(FVector(2400.f));
	auto Plain = [](const TCHAR* Code) { const FColor C = FColor::FromHex(Code); return FLinearColor(C.R / 255.f, C.G / 255.f, C.B / 255.f); };
	if (UMaterialInterface* Base = Paint(TEXT("M_WildSky")))
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Sky);
		Own->SetVectorParameterValue(TEXT("Top"), Plain(Here.Top));
		Own->SetVectorParameterValue(TEXT("Mid"), Plain(Here.Mid));
		Own->SetVectorParameterValue(TEXT("Fg"), Plain(Here.Fog));
		Own->SetVectorParameterValue(TEXT("Far"), Plain(Here.Far));
		Own->SetVectorParameterValue(TEXT("SunColour"), Plain(Here.SunColour));
		Own->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(-Way.Vector()));
		Own->SetScalarParameterValue(TEXT("Cloud"), Here.Cloud);
		Own->SetScalarParameterValue(TEXT("Hz"), Here.Hills);
		Own->SetScalarParameterValue(TEXT("Saw"), Here.Lie == FAshenWild::ELie::Mire ? 1.f : Here.Lie == FAshenWild::ELie::Dunes ? 2.f : Here.Lie == FAshenWild::ELie::Snow ? 3.f : 0.f);
		Sky->SetMaterial(0, Own);
	}
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Keep(Sun);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->Intensity = Here.SunPower;
	Sun->LightColor = FColor::FromHex(Here.SunColour);
	Sun->DynamicShadowDistanceMovableLight = 9000.f;
	Sun->RegisterComponent();
	Sun->SetWorldRotation(Way);
	USkyLightComponent* Air = NewObject<USkyLightComponent>(this);
	Keep(Air);
	Air->SetMobility(EComponentMobility::Movable);
	Air->bRealTimeCapture = true;
	Air->Intensity = Here.AirPower;
	Air->RegisterComponent();
	UExponentialHeightFogComponent* Haze = NewObject<UExponentialHeightFogComponent>(this);
	Keep(Haze);
	Haze->FogDensity = Here.FogThick;
	Haze->FogHeightFalloff = 0.06f;
	Haze->StartDistance = Here.FogFrom;
	Haze->FogMaxOpacity = 0.9f;
	Haze->RegisterComponent();
	Haze->SetFogInscatteringColor(AshenWild::Seen(Here.Fog) * 0.8f);
	AshenGrade::Add(this, AshenGrade::EMood::Day);
}

void AAshenFloor::WildWeather(float DeltaSeconds)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	using ELie = FAshenWild::ELie;
	const ELie Lie = Wilds->Lie;
	const FVector Eye = Camera->GetCameraLocation(), Room(Lie == ELie::Snow ? 1500.0 : 1900.0, Lie == ELie::Snow ? 1500.0 : 1900.0, Lie == ELie::Snow ? 900.0 : Lie == ELie::Dunes ? 260.0 : 420.0);
	if (!Motes)
	{
		// Marsh lights, seeds on the wind, blown sand, falling snow.
		Motes = NewObject<UInstancedStaticMeshComponent>(this);
		Motes->SetStaticMesh(Shape(TEXT("Sphere")));
		Motes->SetupAttachment(RootComponent);
		Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Motes->SetCanEverAffectNavigation(false);
		Motes->SetCastShadow(false);
		Motes->bAffectDynamicIndirectLighting = false;
		Motes->RegisterComponent();
		if (UMaterialInterface* Base = Paint(TEXT("M_AshenGlow")))
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Motes);
			const FLinearColor Colour = AshenWild::Seen(Lie == ELie::Mire ? TEXT("C8FF8A") : Lie == ELie::Moor ? TEXT("F4F0D8") : Lie == ELie::Dunes ? TEXT("E8C090") : TEXT("FFFFFF"));
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour);
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Colour);
			Own->SetScalarParameterValue(TEXT("Power"), Lie == ELie::Mire ? 7.f : 0.3f);
			Motes->SetMaterial(0, Own);
		}
		TArray<FTransform> First;
		First.Init(FTransform(FQuat::Identity, Eye, FVector::ZeroVector), Lie == ELie::Snow ? 420 : Lie == ELie::Dunes ? 150 : Lie == ELie::Mire ? 60 : 80);
		Motes->AddInstances(First, false, true);
		for (int32 Index = 0; Index < First.Num(); ++Index)
		{
			MotePlaces.Add(FVector4(Eye.X + FMath::FRandRange(-Room.X, Room.X), Eye.Y + FMath::FRandRange(-Room.Y, Room.Y), FMath::FRandRange(8.0, Room.Z), FMath::FRand()));
		}
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const double Gust = 0.75 + 0.35 * FMath::Sin(Now * 0.6) + 0.2 * FMath::Sin(Now * 1.7);
	const FVector Wind = Lie == ELie::Snow ? FVector(60.0, 25.0, -115.0) : Lie == ELie::Dunes ? FVector(380.0 * Gust, 60.0, 4.0) : Lie == ELie::Moor ? FVector(105.0 * Gust, 12.0, -4.0) : FVector(4.0, 3.0, 5.0);
	const double Sway = Lie == ELie::Mire ? 34.0 : Lie == ELie::Snow ? 24.0 : 16.0;
	TArray<FTransform> Placed;
	Placed.Reserve(MotePlaces.Num());
	for (FVector4& Mote : MotePlaces)
	{
		FVector At(Mote.X, Mote.Y, Mote.Z);
		At += (Wind * (0.7 + 0.6 * Mote.W) + FVector(FMath::Sin(Now * 0.9 + Mote.W * 40.0), FMath::Cos(Now * 0.8 + Mote.W * 60.0), 0.4 * FMath::Sin(Now * 1.1 + Mote.W * 30.0)) * Sway) * DeltaSeconds;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Off = At[Axis] - Eye[Axis];
			At[Axis] += Off > Room[Axis] ? -2.0 * Room[Axis] : Off < -Room[Axis] ? 2.0 * Room[Axis] : 0.0;
		}
		At.Z = At.Z < 3.0 ? Room.Z : At.Z > Room.Z ? 5.0 : At.Z;
		Mote = FVector4(At, Mote.W);
		const double Glimmer = Lie == ELie::Mire ? FMath::Max(0.0, FMath::Sin(Now * (1.0 + Mote.W) + Mote.W * 50.0)) : 1.0;
		const double Size = (Lie == ELie::Snow ? 0.028 : Lie == ELie::Mire ? 0.03 : Lie == ELie::Dunes ? 0.014 : 0.018) * (0.6 + 0.8 * Mote.W) * Glimmer;
		Placed.Add(FTransform(FRotator(0.0, 9.0, 0.0), At, Lie == ELie::Dunes ? FVector(Size * 6.0, Size, Size) : FVector(Size)));
	}
	Motes->BatchUpdateInstancesTransforms(0, Placed, true, true, true);
}
