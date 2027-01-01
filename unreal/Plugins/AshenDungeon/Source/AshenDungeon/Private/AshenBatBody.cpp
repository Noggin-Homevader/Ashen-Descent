#include "AshenBatBody.h"

#include "AshenCombat.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"

namespace
{
	// The web game's bat skeleton: x to its left, y up, z forward, about one unit to a hero's height.
	struct FBatBone
	{
		const TCHAR* Name;
		int32 Parent;
		double X, Y, Z;
	};

	const FBatBone Bones[] = {
		{ TEXT("body"), -1, 0, .31, -.06 }, { TEXT("head"), 0, 0, .51, .06 }, { TEXT("jaw"), 1, 0, .495, .085 },
		{ TEXT("WLa"), 0, .045, .455, -.012 }, { TEXT("WLb"), 3, .135, .385, -.034 }, { TEXT("WLh"), 4, .235, .525, -.03 }, { TEXT("WLf"), 5, .365, .49, -.045 },
		{ TEXT("WRa"), 0, -.045, .455, -.012 }, { TEXT("WRb"), 7, -.135, .385, -.034 }, { TEXT("WRh"), 8, -.235, .525, -.03 }, { TEXT("WRf"), 9, -.365, .49, -.045 },
		{ TEXT("EL"), 1, .036, .59, .075 }, { TEXT("ER"), 1, -.036, .59, .075 },
	};
	constexpr int32 BoneCount = UE_ARRAY_COUNT(Bones);

	/** Centimetres to one unit of the web game's drawing space. */
	constexpr double Units = 100.0 * 0.775 / 0.459;

	// Rotation then offset, on column vectors, as the web game writes them.
	struct FMove
	{
		double R[3][3];
		FVector T;

		FVector Apply(const FVector& P) const
		{
			return FVector(R[0][0] * P.X + R[0][1] * P.Y + R[0][2] * P.Z, R[1][0] * P.X + R[1][1] * P.Y + R[1][2] * P.Z,
				R[2][0] * P.X + R[2][1] * P.Y + R[2][2] * P.Z) + T;
		}
	};

	void Multiply(const double A[3][3], const double B[3][3], double Out[3][3])
	{
		double Result[3][3];
		for (int32 Row = 0; Row < 3; ++Row)
		{
			for (int32 Column = 0; Column < 3; ++Column)
			{
				Result[Row][Column] = A[Row][0] * B[0][Column] + A[Row][1] * B[1][Column] + A[Row][2] * B[2][Column];
			}
		}
		FMemory::Memcpy(Out, Result, sizeof(Result));
	}

	/** Yaw, then pitch, then roll, about a bone's head. */
	FMove About(const FBatBone& Bone, const FVector& Turn, const FVector& Shift)
	{
		const double CY = FMath::Cos(Turn.X), SY = FMath::Sin(Turn.X), CA = FMath::Cos(Turn.Y), SA = FMath::Sin(Turn.Y),
			CZ = FMath::Cos(Turn.Z), SZ = FMath::Sin(Turn.Z);
		const double Yaw[3][3] = { { CY, 0, SY }, { 0, 1, 0 }, { -SY, 0, CY } };
		const double Pitch[3][3] = { { 1, 0, 0 }, { 0, CA, -SA }, { 0, SA, CA } };
		const double Roll[3][3] = { { CZ, -SZ, 0 }, { SZ, CZ, 0 }, { 0, 0, 1 } };
		FMove Move;
		Move.T = FVector::ZeroVector;
		Multiply(Yaw, Pitch, Move.R);
		Multiply(Move.R, Roll, Move.R);
		const FVector Head(Bone.X, Bone.Y, Bone.Z);
		Move.T = Head - Move.Apply(Head) + Shift;
		return Move;
	}

	/** The web game's y is up and z forward; a mesh here has them the other way round. */
	FVector Swap(const FVector& V)
	{
		return FVector(V.X, V.Z, V.Y);
	}
}

UAshenBatBody::UAshenBatBody()
{
	PrimaryComponentTick.bCanEverTick = true;
}

USceneComponent* UAshenBatBody::Wear(USceneComponent* Parent, float Feet, float Scale)
{
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/AshenDescent/Rigged/bat_rigged/bat_rigged/SkeletalMeshes/bat_rigged.bat_rigged"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Asset || !Parent)
	{
		return nullptr;
	}

	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	TArray<FTransform> InMesh;
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const int32 Above = Skeleton.GetParentIndex(Index);
		const FTransform Local = Skeleton.GetRefBonePose()[Index];
		InMesh.Add(Above == INDEX_NONE ? Local : Local * InMesh[Above]);
		Rest.Emplace(Skeleton.GetBoneName(Index), InMesh[Index]);
	}

	Mesh = NewObject<UPoseableMeshComponent>(Parent->GetOwner());
	Mesh->SetSkinnedAssetAndUpdate(Asset);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	// Wings swing well outside the resting shape.
	Mesh->SetBoundsScale(2.f);
	Mesh->SetupAttachment(Parent);
	Mesh->RegisterComponent();
	// Standing on its own origin, so it hovers as high as the web game draws it. The mesh faces +Y; actors face +X.
	Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Feet), FRotator(0.f, -90.f, 0.f));
	Mesh->SetRelativeScale3D(FVector(Scale));
	Seed = FMath::FRandRange(0.f, 100.f);
	return Mesh;
}

void UAshenBatBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Bat = GetOwner();
	if (!Mesh || !Bat)
	{
		return;
	}
	Time += DeltaTime;
	const bool bAlive = AshenCombat::IsAlive(Bat);
	DeadFor = bAlive ? 0.f : DeadFor + DeltaTime;
	const double HP = AshenCombat::GetNumber(Bat, TEXT("Current HP"));
	Hurt = HP < LastHP ? 1.f : FMath::Max(0.f, Hurt - DeltaTime * 4.f);
	LastHP = HP;

	const double T = Time, Id = Seed;
	const double Moving = FMath::Clamp(Bat->GetVelocity().Size2D() / 300.0, 0.0, 1.0);
	// The down stroke and the up stroke are not alike, and each joint follows the one before it.
	const double W = T * 9.5 + Id * 2;
	auto Beat = [W](double Lag) { const double A = W - Lag; return FMath::Sin(A + .35 * FMath::Sin(A)); };
	const double Rise = FMath::Max(0.0, FMath::Cos(W + .35 * FMath::Sin(W)));
	const double Lean = .62 + Moving * .22 - Hurt * .3;

	// Turns are (yaw, pitch, roll).
	FVector Turn[BoneCount];
	for (FVector& Each : Turn)
	{
		Each = FVector::ZeroVector;
	}
	Turn[0] = FVector(FMath::Sin(T * .8 + Id * 1.3) * .10, Lean + Beat(0) * .05, FMath::Sin(T * 1.1 + Id) * .08);
	Turn[1] = FVector(FMath::Sin(T * 1.7 + Id) * .16, -Lean * .82, 0);
	Turn[2].Y = -.10 + FMath::Max(0.0, FMath::Sin(T * 2.3 + Id * 3) - .8) * 1.2;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double S = Side == 0 ? 1 : -1;
		const int32 Wing = 3 + Side * 4, Ear = 11 + Side;
		if (bAlive)
		{
			Turn[Wing] = FVector(S * (.10 + Beat(0) * .52), 0, -S * Rise * .18);
			Turn[Wing + 1] = FVector(S * (Beat(.45) * .26 - .04), 0, S * Rise * .24);
			Turn[Wing + 2] = FVector(S * Beat(.95) * .38, 0, -S * Rise * .42);
			Turn[Wing + 3] = FVector(S * Beat(1.4) * .42, 0, -S * Rise * .22);
		}
		Turn[Ear] = FVector(S * FMath::Sin(T * 1.9 + Id + S * 2) * .18, -.10 + FMath::Max(0.0, FMath::Sin(T * 2.9 + Id + S) - .7) * .7, 0);
	}

	FVector Root(0, -Beat(1.7) * .028, 0);
	if (!bAlive)
	{
		// It folds up and drops.
		const double D = FMath::Min(1.0, DeadFor * 1.5);
		Turn[0].Y = Lean * (1 - D) + 1.45 * D;
		Turn[0].Z = D * .35;
		Turn[1].Y = -.5 * (1 - D) + .1 * D;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double S = Side == 0 ? 1 : -1;
			const int32 Wing = 3 + Side * 4;
			Turn[Wing] = FVector(S * .25 * D, 0, -S * .45 * D);
			Turn[Wing + 1].Z = S * .35 * D;
			Turn[Wing + 2].Z = -S * (Side == 0 ? .9 : .5) * D;
			Turn[Wing + 3].Z = -S * .5 * D;
		}
		Root = FVector(0, -D * .27, 0);
	}

	FMove Moves[BoneCount];
	for (int32 Index = 0; Index < BoneCount; ++Index)
	{
		const FMove Own = About(Bones[Index], Turn[Index], Index == 0 ? Root : FVector::ZeroVector);
		const int32 Above = Bones[Index].Parent;
		if (Above < 0)
		{
			Moves[Index] = Own;
			continue;
		}
		Multiply(Moves[Above].R, Own.R, Moves[Index].R);
		Moves[Index].T = Moves[Above].Apply(Own.T);
	}

	for (const TPair<FName, FTransform>& Bone : Rest)
	{
		int32 Index = 0;
		while (Index < BoneCount && Bone.Key != FName(Bones[Index].Name))
		{
			++Index;
		}
		if (Index == BoneCount)
		{
			continue;
		}
		const FMove& Move = Moves[Index];
		const FVector Location = Swap(Move.Apply(Swap(Bone.Value.GetLocation()) / Units)) * Units;
		auto Axis = [&Move](const FVector& Way)
		{
			FMove TurnOnly = Move;
			TurnOnly.T = FVector::ZeroVector;
			return Swap(TurnOnly.Apply(Swap(Way)));
		};
		const FQuat Turned = FMatrix(Axis(FVector::XAxisVector), Axis(FVector::YAxisVector), Axis(FVector::ZAxisVector), FVector::ZeroVector).ToQuat();
		Mesh->SetBoneTransformByName(Bone.Key, FTransform(Turned * Bone.Value.GetRotation(), Location, Bone.Value.GetScale3D()), EBoneSpaces::ComponentSpace);
	}
	Mesh->RefreshBoneTransforms();
}
