#include "AshenMonsterBody.h"
#include "Components/PointLightComponent.h"

#include "AshenCombat.h"
#include "AshenDyes.h"
#include "AshenModels.h"
#include "AshenStroll.h"
#include "AshenSparks.h"
#include "AshenWear.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/Paths.h"

// The web game's space: x to the animal's left, y up, z forward, about one unit to a hero's height.
struct UAshenMonsterBody::FRig
{
	struct FBone
	{
		FName Name;
		int32 Parent = -1;
		/** Keeps its own joint on the end of its parent, for models built broader than the recording. */
		bool bChained = false;
	};
	/** A bone's move from its resting place: three rows of rotation, then the offset. */
	struct FMove
	{
		float M[12];
	};
	enum EClip { Idle, Walk, Attack, Death, Clips };

	/** The recorded blow ends at its furthest, and does not come back; and whether there is any blow in it at all. */
	bool bEndsHigh = false, bStill = false;
	/** Radians of walk in one whole step cycle. */
	float Stride = 2.f * PI;
	TArray<FBone> Bones;
	/** Frames of each clip, one move for each bone. */
	TArray<FMove> Clip[Clips];

	bool IsLeg(int32 Bone) const
	{
		const FString Name = Bones[Bone].Name.ToString();
		return Name.StartsWith(TEXT("th")) || Name.StartsWith(TEXT("sh")) || Name.StartsWith(TEXT("ft"));
	}

	int32 Frames(int32 Which) const
	{
		return Clip[Which].Num() / Bones.Num();
	}

	/** Lays the pose at a fractional frame over what is already there, as strongly as Weight. */
	void Blend(int32 Which, float Frame, float Weight, TArray<FMove>& Out, float LegWeight = 1.f) const
	{
		const int32 Count = Frames(Which);
		const int32 First = FMath::Clamp(FMath::FloorToInt32(Frame), 0, Count - 1);
		// Walking comes round to the start; the others stop at their last frame.
		const int32 Second = Which == Walk ? (First + 1) % Count : FMath::Min(First + 1, Count - 1);
		const float Between = FMath::Clamp(Frame - First, 0.f, 1.f);
		// A curve through four frames, not a straight line between two: nothing jerks from one frame to the next.
		const int32 Before = Which == Walk ? (First + Count - 1) % Count : FMath::Max(First - 1, 0);
		const int32 After = Which == Walk ? (Second + 1) % Count : FMath::Min(Second + 1, Count - 1);
		const float T = Between, T2 = T * T, T3 = T2 * T;
		const float W0 = 0.5f * (-T3 + 2.f * T2 - T), W1 = 0.5f * (3.f * T3 - 5.f * T2 + 2.f), W2 = 0.5f * (-3.f * T3 + 4.f * T2 + T), W3 = 0.5f * (T3 - T2);
		for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
		{
			const FMove& Z = Clip[Which][Before * Bones.Num() + Bone];
			const FMove& A = Clip[Which][First * Bones.Num() + Bone];
			const FMove& B = Clip[Which][Second * Bones.Num() + Bone];
			const FMove& C = Clip[Which][After * Bones.Num() + Bone];
			const float Strong = Weight * (IsLeg(Bone) ? LegWeight : 1.f);
			for (int32 Value = 0; Value < 12; ++Value)
			{
				Out[Bone].M[Value] = FMath::Lerp(Out[Bone].M[Value], Z.M[Value] * W0 + A.M[Value] * W1 + B.M[Value] * W2 + C.M[Value] * W3, Strong);
			}
		}
	}
};

namespace
{
	using FRig = UAshenMonsterBody::FRig;

	/** Centimetres to one unit of the web game's drawing space. */
	constexpr double Units = 100.0 * 0.775 / 0.459;

	TSharedPtr<const FRig> LoadRig(const FString& Model)
	{
		static TMap<FString, TSharedPtr<const FRig>> Loaded;
		if (const TSharedPtr<const FRig>* Found = Loaded.Find(Model))
		{
			return *Found;
		}

		TArray<uint8> Data;
		const FString Path = FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Rigs") / (Model + TEXT(".rig"));
		if (!FFileHelper::LoadFileToArray(Data, *Path, FILEREAD_Silent))
		{
			return nullptr;
		}
		int64 At = 0;
		auto Read = [&Data, &At](void* Into, int64 Size)
		{
			if (At + Size > Data.Num())
			{
				return false;
			}
			FMemory::Memcpy(Into, Data.GetData() + At, Size);
			At += Size;
			return true;
		};

		char Magic[4];
		int32 BoneCount = 0, Human = 0;
		TSharedPtr<FRig> Rig = MakeShared<FRig>();
		if (!Read(Magic, 4) || FMemory::Memcmp(Magic, "ARIG", 4) != 0 || !Read(&BoneCount, 4) || !Read(&Human, 4)
			|| !Read(&Rig->Stride, 4) || BoneCount <= 0 || BoneCount > 64)
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < BoneCount; ++Index)
		{
			char Name[17] = {};
			int32 Parent = -1, Chained = 0;
			float Head[3];
			if (!Read(Name, 16) || !Read(&Parent, 4) || !Read(&Chained, 4) || !Read(Head, 12) || Parent >= Index)
			{
				return nullptr;
			}
			Rig->Bones.Add({ FName(ANSI_TO_TCHAR(Name)), Parent, Chained != 0 && Parent >= 0 });
		}
		for (TArray<FRig::FMove>& Clip : Rig->Clip)
		{
			int32 Frames = 0;
			if (!Read(&Frames, 4) || Frames <= 0 || Frames > 1000)
			{
				return nullptr;
			}
			Clip.SetNumUninitialized(Frames * BoneCount);
			if (!Read(Clip.GetData(), Clip.Num() * sizeof(FRig::FMove)))
			{
				return nullptr;
			}
		}
		// How far each frame of the blow is from its first.
		const TArray<FRig::FMove>& Hits = Rig->Clip[FRig::Attack];
		const int32 Last = Hits.Num() / BoneCount - 1;
		float Most = 0.f, End = 0.f, Worst = 0.f;
		for (int32 Frame = 0; Frame <= Last; ++Frame)
		{
			float Sum = 0.f;
			for (int32 Bone = 0; Bone < BoneCount; ++Bone)
			{
				float Own = 0.f;
				for (int32 Value = 0; Value < 9; ++Value)
				{
					Own += FMath::Square(Hits[Frame * BoneCount + Bone].M[Value] - Hits[Bone].M[Value]);
				}
				Sum += Own;
				Worst = FMath::Max(Worst, Own);
			}
			Most = FMath::Max(Most, Sum);
			End = Sum;
		}
		Rig->bEndsHigh = End > Most * 0.6f;
		Rig->bStill = Worst < 0.02f;
		Loaded.Add(Model, Rig);
		return Rig;
	}

	/** The web game's y is up and z forward; a mesh here has them the other way round. */
	FVector Swap(const FVector& V)
	{
		return FVector(V.X, V.Z, V.Y);
	}

	FVector Turned(const FRig::FMove& Move, const FVector& P)
	{
		return FVector(Move.M[0] * P.X + Move.M[1] * P.Y + Move.M[2] * P.Z, Move.M[3] * P.X + Move.M[4] * P.Y + Move.M[5] * P.Z,
			Move.M[6] * P.X + Move.M[7] * P.Y + Move.M[8] * P.Z);
	}

	/** A blow on its own; and one struck in a fight, where the hurt comes 0.47 seconds in, as the blow lands. */
	constexpr float BlowSeconds = 0.55f, FightSeconds = 0.9f;
	/** The standing pose was recorded at this many frames a second. */
	constexpr float IdleRate = 16.f;
}

UAshenMonsterBody::UAshenMonsterBody()
{
	PrimaryComponentTick.bCanEverTick = true;
}

USceneComponent* UAshenMonsterBody::Wear(USceneComponent* Parent, const TCHAR* Model, float Feet, float Scale)
{
	if (!Parent || !Model)
	{
		return nullptr;
	}
	Kind_ = Model;
	// The elementals stand on others' movement: stone walks as an orc does, and the rest hang in the air like a wraith.
	const bool bElemental = FString(Model).StartsWith(TEXT("e")), bTailed = bElemental && FCString::Strcmp(Model, TEXT("estone"));
	// The lynx was made on the wolf's own bones, and goes as it goes.
	Rig = LoadRig(bTailed ? TEXT("wraith") : bElemental ? TEXT("orc") : FCString::Strcmp(Model, TEXT("lynx")) == 0 ? TEXT("wolf") : Model);
	const FString Name = FString(Model) + TEXT("_rigged");
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr,
		*FString::Printf(TEXT("/Game/AshenDescent/Rigged/%s/%s/SkeletalMeshes/%s.%s"), *Name, *Name, *Name, *Name), nullptr,
		LOAD_NoWarn | LOAD_Quiet);
	if (!Rig || !Asset)
	{
		return nullptr;
	}

	ReadRest(Asset);
	Mesh = AddMesh(Parent, Asset);
	// The wraith's rags hang below its feet, so it floats.
	const FString Which(Model);
	const bool bFloats = Which == TEXT("wraith") || bTailed;
	const float Lift = bTailed ? 20.f : bFloats ? 32.f : 0.f;
	Stand = FVector(0.f, 0.f, Feet + Lift * Scale);
	Hover = Lift * Scale;
	bTail = bTailed;
	bRolls = Which == TEXT("taur");
	// The imp's wings stand out behind it, so it goes down on its face.
	FallPitch = bRolls ? 0.f : Which == TEXT("imp") ? -86.f : 86.f;
	Lie = bRolls ? 28.f : Which == TEXT("imp") ? 30.f : 16.f;
	bTopples = bRolls || Which == TEXT("imp") || Which == TEXT("goblin") || Which == TEXT("skel") || Which == TEXT("orc")
		|| bElemental || Which == TEXT("cult") || Which == TEXT("wraith") || Which == TEXT("golem") || Which == TEXT("abom2");
	bOwnBlows = Rig->bStill && Which != TEXT("taur");
	bRears = Which == TEXT("bear");
	Gain = Which == TEXT("wolf") || Which == TEXT("lynx") ? 1.25f : Which == TEXT("spider") ? 1.1f : 1.f;
	if (bRolls)
	{
		// A goblin from the waist up, grafted at the withers.
		Rider = NewObject<UAshenMonsterBody>(Parent->GetOwner());
		Rider->RegisterComponent();
		Rider->bRides = true;
		if (USceneComponent* Goblin = Rider->Wear(Mesh, TEXT("goblin"), 0.f, 0.86f))
		{
			Goblin->SetRelativeLocationAndRotation(FVector(0.f, 50.f, 34.f), FRotator::ZeroRotator);
		}
		else
		{
			Rider->DestroyComponent();
			Rider = nullptr;
		}
	}
	// The mesh faces +Y; actors face +X.
	Mesh->SetRelativeLocationAndRotation(Stand, FRotator(0.f, -90.f, 0.f));
	Mesh->SetRelativeScale3D(FVector(Scale));

	// Sets each one apart so a group does not move in step.
	Time = FMath::FRandRange(0.f, 30.f);
	Phase = FMath::FRandRange(0.f, Rig->Stride);
	return Mesh;
}

FBox UAshenMonsterBody::Frame() const
{
	FBox Is(ForceInit);
	if (!Mesh)
	{
		return Is;
	}
	const FTransform At = Mesh->GetRelativeTransform();
	for (const TPair<FName, FTransform>& Each : Rest)
	{
		const FString Name = Each.Key.ToString();
		// Wings and the ends of tails are air more than body.
		if (Each.Key == NAME_None || Name.StartsWith(TEXT("W")) || Name.StartsWith(TEXT("w")) || Name == TEXT("t4") || Name == TEXT("t5"))
		{
			continue;
		}
		Is += At.TransformPosition(Each.Value.GetLocation());
	}
	// Flesh about the bones, and a head above the last of them.
	const double Flesh = 15.0 * At.GetScale3D().Z;
	return Is.IsValid ? Is.ExpandBy(FVector(Flesh, Flesh, Flesh * 0.8)) : Is;
}

void UAshenMonsterBody::ReadRest(const USkeletalMesh* Asset)
{
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	TArray<FTransform> InMesh;
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		const int32 Above = Skeleton.GetParentIndex(Index);
		const FTransform Local = Skeleton.GetRefBonePose()[Index];
		InMesh.Add(Above == INDEX_NONE ? Local : Local * InMesh[Above]);
	}
	for (const FRig::FBone& Bone : Rig->Bones)
	{
		const int32 Index = Skeleton.FindBoneIndex(Bone.Name);
		Rest.Emplace(Index == INDEX_NONE ? NAME_None : Bone.Name, Index == INDEX_NONE ? FTransform::Identity : InMesh[Index]);
	}
}

UPoseableMeshComponent* UAshenMonsterBody::AddMesh(USceneComponent* Parent, USkeletalMesh* Asset)
{
	UPoseableMeshComponent* Made = NewObject<UPoseableMeshComponent>(Parent->GetOwner());
	Made->SetSkinnedAssetAndUpdate(Asset);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	// Limbs, tails and wings swing outside the resting shape.
	Made->SetBoundsScale(2.f);
	Made->SetupAttachment(Parent);
	Made->RegisterComponent();
	return Made;
}

bool UAshenMonsterBody::WearFolk(USceneComponent* Parent, const TArray<FString>& Asked, const FAshenPalette& Palette, float Scale, float Broad, int32 Trait)
{
	Rig = LoadRig(TEXT("folk"));
	if (!Parent || !Rig)
	{
		return false;
	}
	const TArray<FString> Outfit = AshenWear::Masked(Asked);
	bFolk = true;
	Act.Time = FMath::FRandRange(0.f, 40.f);
	Tempo = FMath::FRandRange(0.9f, 1.1f);
	Height = Scale;
	// Hair is not worn outside a hood or a closed helm.
	const bool bHooded = Outfit.ContainsByPredicate([](const FString& Each) { return Each == TEXT("aehood") || Each == TEXT("aecowl") || Each == TEXT("aemask") || Each == TEXT("aeplague") || Each == TEXT("aegreat") || Each == TEXT("aesallet"); });
	Stand = FVector::ZeroVector;
	bFullHair = !Outfit.ContainsByPredicate([](const FString& Each) { return Each == TEXT("aepoint") || Each == TEXT("aewide") || Each == TEXT("aecap") || Each == TEXT("aeopen"); });
	bool bPerson = false;
	for (const FString& Name : Outfit)
	{
		const bool bBrow = Name.StartsWith(TEXT("kem")) || Name.StartsWith(TEXT("kef")), bBeard = Name.StartsWith(TEXT("kb")) && Name != TEXT("kbob") && Name != TEXT("kbraid");
		if (bHooded && Name.StartsWith(TEXT("k")) && !bBrow && !(bBeard && !Outfit.Contains(TEXT("aegreat"))))
		{
			continue;
		}
		// The heads and hair are the heroes' own.
		UStaticMesh* Hat = AshenWear::FindHat(Name);
		UStaticMesh* Fine = Hat ? Hat : AshenWear::FindFine(Name);
		bPerson |= Fine && !Hat;
		USkeletalMesh* Asset = Fine ? nullptr : AshenWear::FindPart(Name);
		UMeshComponent* Part = nullptr;
		if (Asset)
		{
			UPoseableMeshComponent* Posed = AddMesh(Parent, Asset);
			Part = Posed;
			if (!Mesh)
			{
				ReadRest(Asset);
				Mesh = Posed;
			}
			else
			{
				Others.Add(Posed);
			}
		}
		else if (UStaticMesh* Hair = Fine ? Fine : AshenWear::FindLoose(Name))
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
			Piece->SetStaticMesh(Hair);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCanEverAffectNavigation(false);
			Piece->SetupAttachment(Mesh ? static_cast<USceneComponent*>(Mesh) : Parent);
			Piece->RegisterComponent();
			Loose.Add(Piece);
			Part = Piece;
		}
		if (Part)
		{
			if (Hat)
			{
				AshenWear::PaintHat(Cast<UStaticMeshComponent>(Part));
			}
			else if (Fine)
			{
				AshenWear::PaintFine(Cast<UStaticMeshComponent>(Part), Name, Trait);
			}
			else
			{
				AshenWear::Cover(Part, Name, Outfit);
			}
			AshenWear::Colour(Part, Name, Outfit, Palette);
		}
	}
	for (UPoseableMeshComponent* Each : Others)
	{
		Each->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		Each->SetRelativeScale3D(FVector(Scale * Broad, Scale * Broad, Scale));
	}
	if (Mesh)
	{
		Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		Mesh->SetRelativeScale3D(FVector(Scale * Broad, Scale * Broad, Scale));
	}
	for (int32 Side = 0; bPerson && Mesh && Side < 2; ++Side)
	{
		const FString Name = Side == 0 ? TEXT("hand_relax_L_fine") : TEXT("hand_relax_R_fine");
		UStaticMesh* Hand = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/Fine/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Hand)
		{
			break;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
		Piece->SetStaticMesh(Hand);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetupAttachment(Mesh);
		Piece->RegisterComponent();
		if (UMaterialInstanceDynamic* Own = Piece->GetMaterial(0) ? UMaterialInstanceDynamic::Create(Piece->GetMaterial(0), Piece) : nullptr)
		{
			Own->SetVectorParameterValue(TEXT("Skin"), Palette.Skin);
			Piece->SetMaterial(0, Own);
		}
		Palms.Add(Piece);
	}
	Time = FMath::FRandRange(0.f, 30.f);
	Phase = FMath::FRandRange(0.f, Rig->Stride);
	return Mesh != nullptr;
}

void UAshenMonsterBody::Arm(const FString& Weapon, bool bLeft, bool bUpright, bool bShield)
{
	if (Rider)
	{
		Rider->Arm(Weapon, bLeft, bUpright, bShield);
		return;
	}
	if (!Mesh || !Rig)
	{
		return;
	}
	HeldKind = Weapon.Left(2);
	// A minotaur struck with its empty hand.
	bOwnBlows |= !HeldKind.IsEmpty() && Rest.ContainsByPredicate([](const TPair<FName, FTransform>& Each) { return Each.Key == TEXT("FRfa"); });
	auto Bone = [this](std::initializer_list<const TCHAR*> Names) -> const TPair<FName, FTransform>*
	{
		for (const TCHAR* Name : Names)
		{
			for (const TPair<FName, FTransform>& Each : Rest)
			{
				if (Each.Key == Name)
				{
					return &Each;
				}
			}
		}
		return nullptr;
	};
	auto Hold = [this](UStaticMesh* Model, const TPair<FName, FTransform>* On, const FVector& Fist, const FVector& Along, const FVector& Edge, float Size, const FVector& Lift)
	{
		if (!Model || !On)
		{
			return;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Mesh->GetOwner());
		Piece->SetStaticMesh(Model);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetupAttachment(Mesh);
		Piece->RegisterComponent();
		const FQuat Lie = FRotationMatrix::MakeFromZX(Along.GetSafeNormal(), Edge.GetSafeNormal()).ToQuat();
		Held.Add({ Piece, On->Key, FTransform(Lie, Fist + Lie.RotateVector(Lift * Size), FVector(Size)), Fist });
	};
	// The files face +Y, with the right hand at -X. Those with hands have a bone for each; the others end at the forearm.
	const bool bHands = Bone({ TEXT("hdR") }) != nullptr;
	const TPair<FName, FTransform>* Right = Bone({ TEXT("hdR"), TEXT("FRfa"), TEXT("FRl") });
	const TPair<FName, FTransform>* Left = Bone({ TEXT("hdL"), TEXT("FLfa"), TEXT("FLl") });
	const TPair<FName, FTransform>* On = bLeft ? Left : Right;
	if (!Weapon.IsEmpty() && On)
	{
		UStaticMesh* Model = AshenModels::Pack(TEXT("Weapons"), *Weapon);
		// The fist is a little past the wrist, down the hanging arm.
		const FVector Fist = On->Value.GetLocation() + (bHands ? FVector(0.f, 2.f, -7.f) : FVector(0.f, 4.f, On->Key == TEXT("FRl") ? -14.f : -34.f));
		const FString Kind = Weapon.Left(2);
		const bool bBlade = Kind == TEXT("sw") || Kind == TEXT("gs") || Kind == TEXT("dg");
		const FVector Lift(0.f, 0.f, bBlade ? 6.f : 0.f);
		if (bLeft)
		{
			Hold(Model, On, Fist, FVector(0.0, 0.12, 1.0), FVector(-1.0, 0.0, 0.0), 1.f, Lift);
		}
		else if (bUpright)
		{
			Hold(Model, On, Fist, FVector(0.0, 0.22, 0.97), FVector(0.0, 0.97, -0.22), bHands ? 1.f : 1.4f, Lift);
		}
		else if (Kind == TEXT("xb"))
		{
			Hold(Model, On, Fist, FVector(0.0, 1.0, 0.05), FVector(-1.0, 0.0, 0.0), 1.f, Lift);
		}
		else
		{
			// Forward from the fist, a little up, edge down.
			Hold(Model, On, Fist, FVector(0.0, 0.86, 0.5), FVector(0.0, 0.5, -0.86), bHands ? 1.f : 1.5f, Lift);
		}
	}
	if (bShield && Left)
	{
		static const TCHAR* Shields[] = { TEXT("sh_round"), TEXT("sh_buckler"), TEXT("sh_targe"), TEXT("sh_kite") };
		const FTransform& At = Left->Value;
		// Strapped to the forearm, its face outward and forward.
		Hold(AshenModels::Pack(TEXT("Shields"), Shields[FMath::RandHelper(4)]), Left, At.GetLocation() + FVector(7.f, 6.f, 6.f), FVector(0.0, 0.0, 1.0), FVector(0.6, -0.8, 0.0), 1.3f, FVector::ZeroVector);
		if (!Held.IsEmpty())
		{
			Held.Last().bShield = true;
		}
	}
}

UStaticMeshComponent* UAshenMonsterBody::Hang(const TCHAR* Craft, FName Bone, const FLinearColor& Light)
{
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Craft, Craft, Craft), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Model || !Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Mesh->GetOwner());
	Piece->SetStaticMesh(Model);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetupAttachment(Mesh);
	Piece->RegisterComponent();
	if (UMaterialInstanceDynamic* Own = Piece->CreateDynamicMaterialInstance(0))
	{
		const FLinearColor Lit = Light / FMath::Max(Light.GetMax(), 0.05f);
		Own->SetVectorParameterValue(TEXT("Rune"), Lit);
		Own->SetVectorParameterValue(TEXT("Gem"), Lit);
	}
	FHeld& New = Held.AddDefaulted_GetRef();
	New.Piece = Piece;
	New.Bone = Bone;
	New.At = FTransform::Identity;
	// It is no weapon: no blow turns it in the hand.
	New.bShield = true;
	return Piece;
}

namespace
{
	/** How likely one of this kind is to have a piece: for the common sort, for brutes, and for those who lead. Leaders have it all. */
	float Share(const FString& Kind, const FString& Bone, int32 Standing)
	{
		if (Standing >= 2 || Kind == TEXT("dragon"))
		{
			return 1.f;
		}
		const bool bBrute = Standing == 1;
		struct FRule { const TCHAR* Kind; const TCHAR* Bones; float Common, Brute; };
		// Antlers, crowns, haloes, banners and trophies are earned. Claws, tusks, manes and shrouds are only what they are.
		static const FRule Rules[] = {
			{ TEXT("bear"), TEXT("neck"), .35f, 1.f }, { TEXT("bear"), TEXT("FLl FRl BLl BRl"), .25f, 1.f }, { TEXT("bear"), TEXT("chest"), 0.f, .5f }, { TEXT("bear"), TEXT("head root"), 0.f, 0.f },
			{ TEXT("wolf"), TEXT("neck t1 FLl FRl BLl BRl"), .7f, 1.f }, { TEXT("wolf"), TEXT("chest head root"), 0.f, .3f },
			{ TEXT("orc"), TEXT("head"), .55f, 1.f }, { TEXT("orc"), TEXT("faL faR"), .4f, .9f }, { TEXT("orc"), TEXT("shL shR"), .2f, .8f }, { TEXT("orc"), TEXT("torso"), 0.f, .2f },
			{ TEXT("goblin"), TEXT("head"), .5f, .8f }, { TEXT("goblin"), TEXT("faL faR"), .4f, .8f }, { TEXT("goblin"), TEXT("torso"), .15f, .3f },
			{ TEXT("skel"), TEXT("faL faR"), .3f, .5f }, { TEXT("skel"), TEXT("torso"), .08f, .35f }, { TEXT("skel"), TEXT("head"), 0.f, 0.f },
			{ TEXT("cult"), TEXT("hdL"), .3f, .5f }, { TEXT("cult"), TEXT("torso"), .15f, .4f }, { TEXT("cult"), TEXT("head"), 0.f, .1f },
			{ TEXT("spider"), TEXT("abd ceph"), .15f, .7f }, { TEXT("spider"), TEXT("uL0 uL1 uL2 uL3 uR0 uR1 uR2 uR3"), .3f, 1.f },
			{ TEXT("crab"), TEXT("body"), .3f, .8f }, { TEXT("croc"), TEXT("head neck chest"), .25f, .8f },
			{ TEXT("mino"), TEXT("torso"), .1f, .5f }, { TEXT("mino"), TEXT("FLfa FRfa"), .5f, 1.f }, { TEXT("taur"), TEXT("body"), .15f, .5f }, { TEXT("taur"), TEXT("FLm FRm BLm BRm"), .3f, .8f },
			{ TEXT("imp"), TEXT("body"), .5f, .9f }, { TEXT("wraith"), TEXT("head"), 0.f, .3f }, { TEXT("golem"), TEXT("head"), .25f, .8f }, { TEXT("golem"), TEXT("shL shR"), .4f, 1.f } };
		for (const FRule& Each : Rules)
		{
			TArray<FString> Of;
			FString(Each.Bones).ParseIntoArray(Of, TEXT(" "));
			if (Kind == Each.Kind && Of.Contains(Bone))
			{
				return bBrute ? Each.Brute : Each.Common;
			}
		}
		return 1.f;
	}
}

void UAshenMonsterBody::Deck(int32 Standing)
{
	static TMap<FString, TArray<FString>> Carved;
	if (Carved.IsEmpty())
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Features.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid())
		{
			for (const auto& Each : Root->Values)
			{
				TArray<FString>& Bones = Carved.Add(FString(Each.Key));
				for (const TSharedPtr<FJsonValue>& Bone : Each.Value->AsArray())
				{
					Bones.Add(Bone->AsString());
				}
			}
		}
		Carved.FindOrAdd(TEXT(""));
	}
	// The fire, venom or cold that shows in each kind.
	static const TMap<FString, FLinearColor> Lights = { { TEXT("dragon"), FLinearColor(1.f, .33f, .06f) }, { TEXT("wolf"), FLinearColor(1.f, .32f, .06f) }, { TEXT("spider"), FLinearColor(.55f, 1.f, .12f) }, { TEXT("skel"), FLinearColor(.25f, 1.f, .55f) }, { TEXT("cult"), FLinearColor(1.f, .30f, .10f) },
		{ TEXT("wraith"), FLinearColor(.30f, .85f, 1.f) }, { TEXT("golem"), FLinearColor(1.f, .62f, .16f) }, { TEXT("imp"), FLinearColor(1.f, .36f, .05f) }, { TEXT("taur"), FLinearColor(1.f, .30f, .05f) } };
	if (const TArray<FString>* Bones = Carved.Find(Kind_))
	{
		const FLinearColor* Lit = Lights.Find(Kind_);
		// Both sides alike: one throw for every set of pieces that go together.
		TMap<FString, float> Lots;
		for (const FString& Bone : *Bones)
		{
			const FString Pair = Bone.Replace(TEXT("L"), TEXT(""), ESearchCase::CaseSensitive).Replace(TEXT("R"), TEXT(""), ESearchCase::CaseSensitive).Replace(TEXT("F"), TEXT(""), ESearchCase::CaseSensitive).Replace(TEXT("B"), TEXT(""), ESearchCase::CaseSensitive);
			const FString Set = Pair.Len() > 1 && FChar::IsDigit(Pair[Pair.Len() - 1]) ? Pair.LeftChop(1) : Pair;
			float* Lot = Lots.Find(Set);
			if ((Lot ? *Lot : Lots.Add(Set, FMath::FRand())) >= Share(Kind_, Bone, Standing))
			{
				continue;
			}
			if (UStaticMeshComponent* Piece = Hang(*FString::Printf(TEXT("mon_%s_%s"), *Kind_, *Bone), FName(*Bone), Lit ? *Lit : FLinearColor(1.f, .5f, .15f)))
			{
				Piece->SetCullDistance(5200.f);
				if (UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)))
				{
					Own->SetScalarParameterValue(TEXT("Loose"), 1.f);
					Own->SetScalarParameterValue(TEXT("Live"), 2.f);
					Own->SetScalarParameterValue(TEXT("Power"), 4.f);
				}
			}
		}
	}
	if (Rider)
	{
		Rider->Deck(Standing);
	}
}

void UAshenMonsterBody::Husk(const TCHAR* Kind, const FLinearColor& Light)
{
	bool bAny = false;
	for (const TPair<FName, FTransform>& Each : TArray<TPair<FName, FTransform>>(Rest))
	{
		if (!Each.Key.IsNone())
		{
			bAny |= Hang(*FString::Printf(TEXT("%s_%s"), Kind, *Each.Key.ToString()), Each.Key, Light) != nullptr;
		}
	}
	if (bAny)
	{
		Mesh->SetVisibility(false, false);
	}
}

void UAshenMonsterBody::Patchwork(const TMap<FName, FName>& Sewn)
{
	if (!Mesh)
	{
		return;
	}
	for (UPoseableMeshComponent* Each : Others)
	{
		Each->DestroyComponent();
	}
	Others.Reset();
	const TPair<const TCHAR*, const TCHAR*> Places[] = { { TEXT("hide"), TEXT("plain") }, { TEXT("head"), TEXT("own") }, { TEXT("arms"), TEXT("none") }, { TEXT("legs"), TEXT("boots") }, { TEXT("back"), TEXT("") } };
	for (const TPair<const TCHAR*, const TCHAR*>& Place : Places)
	{
		auto Find = [&Place](const FString& Key) -> USkeletalMesh*
		{
			const FString Name = FString::Printf(TEXT("abp_%s_%s"), Place.Key, *Key);
			return Key.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Rigged/abom_grafts/%s/%s/SkeletalMeshes/%s.%s"), *Name, *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		};
		const FName* Has = Sewn.Find(Place.Key);
		USkeletalMesh* Piece = Has ? Find(Has->ToString()) : nullptr;
		Piece = Piece ? Piece : Find(Place.Value);
		if (Piece)
		{
			Others.Add(AddMesh(Mesh->GetAttachParent(), Piece));
		}
	}
	// Without all of himself he keeps the body he came with.
	if (Others.Num() < 4)
	{
		for (UPoseableMeshComponent* Each : Others)
		{
			Each->DestroyComponent();
		}
		Others.Reset();
		return;
	}
	Mesh->SetVisibility(false, false);
}

void UAshenMonsterBody::Suit(const FLinearColor& Light)
{
	if (!Mesh)
	{
		return;
	}
	Husk(TEXT("spirit"), Light);
	if (!Mesh->IsVisible())
	{
		// Nothing is in it but this.
		UPointLightComponent* Soul = NewObject<UPointLightComponent>(Mesh->GetOwner());
		Soul->SetupAttachment(Mesh);
		Soul->IntensityUnits = ELightUnits::Candelas;
		Soul->Intensity = 26.f;
		Soul->AttenuationRadius = 360.f;
		Soul->LightColor = (Light / FMath::Max(Light.GetMax(), 0.05f)).ToFColor(true);
		Soul->CastShadows = false;
		Soul->RegisterComponent();
		Soul->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	}
}

void UAshenMonsterBody::Steep(const FLinearColor& Dye)
{
	for (int32 Slot = 0; Mesh && Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Base = Mesh->GetMaterial(Slot);
		FLinearColor Own;
		if (Base && Base->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Dye")), Own))
		{
			UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base, Mesh);
			Dyed->SetVectorParameterValue(TEXT("Dye"), Dye);
			Mesh->SetMaterial(Slot, Dyed);
		}
	}
}

bool UAshenMonsterBody::Through()
{
	const bool bNow = bPassed;
	bPassed = false;
	return bNow;
}

void UAshenMonsterBody::Trail() const
{
	const AActor* Monster = GetOwner();
	const auto Is = [this](std::initializer_list<const TCHAR*> Kinds) { for (const TCHAR* Each : Kinds) { if (HeldKind == Each) { return true; } } return false; };
	if (!Monster || !Mesh || Is({ TEXT("lb"), TEXT("sb"), TEXT("wb"), TEXT("xb"), TEXT("st"), TEXT("sk"), TEXT("wd") }))
	{
		return;
	}
	FAshenLook Look = FAshenLook::Of(TEXT("Blade"));
	Look.Way = FRotator(0.f, Monster->GetActorRotation().Yaw, 0.f);
	Look.Beat = Style;
	// Duller than the hero's own: a flash of iron and no more.
	Look.bTinted = true;
	Look.Main = FLinearColor(0.62f, 0.58f, 0.52f);
	Look.Second = FLinearColor(0.35f, 0.3f, 0.28f);
	const bool bGreat = Is({ TEXT("gs"), TEXT("ga"), TEXT("gm") }), bFists = HeldKind.IsEmpty();
	const bool bPounds = bFists && bOwnBlows;
	// The same choice the arms make in Swing.
	Look.Blow = Is({ TEXT("sp"), TEXT("hl") }) ? (Style % 3 == 2 ? 1 : 3) : Is({ TEXT("dg") }) ? (Style % 2 ? 2 : 3) : Is({ TEXT("sc") }) ? 1 : bPounds ? 4 : bFists ? 5 : Style % 2 ? 1 : 2;
	const float Size = Mesh->GetComponentScale().Z;
	AAshenSparks::Play(GetWorld(), Monster->GetActorLocation() + Look.Way.Vector() * 40.f * Size, EAshenSpell::Slash, (bGreat ? 150.f : Is({ TEXT("sp"), TEXT("hl"), TEXT("sc") }) ? 140.f : 105.f) * FMath::Clamp(Size, 0.8f, 1.6f), 0.f, nullptr, &Look);
}

void UAshenMonsterBody::Strike()
{
	if (Blow < 0.f)
	{
		Blow = 0.f;
		bCut = false;
		// Not the same blow over and over.
		Style = Blows++;
		Takes = BlowSeconds;
	}
	if (Rider)
	{
		Rider->Strike();
	}
}

void UAshenMonsterBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Monster = GetOwner();
	if (!Mesh || !Rig || !Monster)
	{
		return;
	}
	const bool bAlive = AshenCombat::IsAlive(Monster);
	DeadFor = bAlive ? 0.f : DeadFor + DeltaTime;
	const double HP = AshenCombat::GetNumber(Monster, TEXT("Current HP"));
	Hurt = HP < LastHP ? 1.f : FMath::Max(0.f, Hurt - DeltaTime * 4.f);
	LastHP = HP;

	// A blow starts when the hidden stand-in swings, so it winds up before it lands.
	const ACharacter* Character = Cast<ACharacter>(Monster);
	const UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	const bool bSwinging = Anim && Anim->IsAnyMontagePlaying();
	if (bSwinging && !bWasSwinging)
	{
		const bool bNew = Blow < 0.1f;
		Strike();
		Takes = bNew ? FightSeconds : Takes;
	}
	bWasSwinging = bSwinging;
	if (Blow >= 0.f)
	{
		Blow += DeltaTime;
		if (Blow > (bFolk ? AshenStroll::GestureSeconds : Takes))
		{
			Blow = -1.f;
		}
	}

	const float Speed = Monster->GetVelocity().Size2D();
	Moving = FMath::FInterpTo(Moving, FMath::Clamp(Speed / 200.f, 0.f, 1.f), DeltaTime, 10.f);
	Time += DeltaTime;
	Phase = FMath::Fmod(Phase + FMath::Min(Speed * 0.03f, 14.f) * DeltaTime, Rig->Stride);

	TArray<FRig::FMove> Pose;
	Pose.SetNumZeroed(Rig->Bones.Num());

	// Standing: round and round, the last second fading into the first so it has no jump.
	const int32 IdleFrames = Rig->Frames(FRig::Idle);
	const float Fade = FMath::Min(IdleRate, IdleFrames * 0.25f);
	const float Loop = IdleFrames - Fade;
	const float Frame = FMath::Fmod(Time * IdleRate, Loop);
	Rig->Blend(FRig::Idle, Frame, 1.f, Pose);
	if (Frame < Fade)
	{
		Rig->Blend(FRig::Idle, Frame + Loop, 1.f - Frame / Fade, Pose);
	}
	if (Moving > 0.01f)
	{
		Rig->Blend(FRig::Walk, Phase / Rig->Stride * Rig->Frames(FRig::Walk), Moving, Pose);
	}
	Thrown = 0.f;
	float Struck = 0.f, Through = 0.f;
	const TArray<FRig::FMove> Calm = bRears && Blow >= 0.f ? Pose : TArray<FRig::FMove>();
	if (Blow >= 0.f)
	{
		const float Even = Blow / (bFolk ? AshenStroll::GestureSeconds : Takes);
		// It gathers slowly, goes through quickly and settles slowly, and still lands at the same moment.
		// A blow recorded only as far as its height lands there, and is let go from there.
		const bool bLands = !bFolk && Rig->bEndsHigh && !Rig->bStill;
		const float Along = bFolk ? Even : bRears ? FMath::Min(Even / 0.58f, 1.f) : bLands ? FMath::SmoothStep(0.14f, 0.52f, Even) : Even - 0.55f * FMath::Sin(UE_TWO_PI * Even) / UE_TWO_PI;
		const float Weight = FMath::SmoothStep(0.f, 1.f, FMath::Min(Even * 5.f, (1.f - Even) * (bLands ? 2.4f : 3.6f)));
		Struck = bOwnBlows && !bFolk && bAlive ? Weight : 0.f;
		if (!bFolk && bAlive && !bCut && Even > 0.40f)
		{
			bCut = bPassed = true;
			if (bTrails)
			{
				Trail();
			}
		}
		Through = Even;
		// The legs of one that is walking go on walking.
		Rig->Blend(FRig::Attack, Along * (Rig->Frames(FRig::Attack) - 1), bOwnBlows && !bFolk ? 0.f : Weight * Gain, Pose, 1.f - 0.75f * Moving);
		Thrown = bFolk ? 0.f : (FMath::SmoothStep(0.34f, 0.52f, Even) * (1.f - FMath::SmoothStep(0.55f, 1.f, Even)) - 0.45f * FMath::SmoothStep(0.f, 0.26f, Even) * (1.f - FMath::SmoothStep(0.28f, 0.44f, Even)));
	}
	if (!bAlive)
	{
		Rig->Blend(FRig::Death, FMath::Min(DeadFor, 1.f) * (Rig->Frames(FRig::Death) - 1), FMath::Min(DeadFor * 8.f, 1.f), Pose);
	}

	TMap<FName, FTransform> Now;
	const auto Lay = [this](const TArray<FRig::FMove>& Pose)
	{
	TArray<FTransform> Placed;
	Placed.Init(FTransform::Identity, Rig->Bones.Num());
	TArray<FVector> Joints;
	Joints.SetNumZeroed(Rig->Bones.Num());
	for (int32 Index = 0; Index < Rig->Bones.Num(); ++Index)
	{
		const FRig::FBone& Bone = Rig->Bones[Index];
		const FRig::FMove& Move = Pose[Index];
		const FTransform& At = Rest[Index].Value;
		const FVector Own = Swap(At.GetLocation()) / Units;
		if (Bone.bChained)
		{
			const FVector Above = Swap(Rest[Bone.Parent].Value.GetLocation()) / Units;
			Joints[Index] = Joints[Bone.Parent] + Turned(Pose[Bone.Parent], Own - Above);
		}
		else
		{
			Joints[Index] = Turned(Move, Own) + FVector(Move.M[9], Move.M[10], Move.M[11]);
		}
		if (Rest[Index].Key == NAME_None)
		{
			continue;
		}
		const FTransform Change(FMatrix(Swap(Turned(Move, Swap(FVector::XAxisVector))), Swap(Turned(Move, Swap(FVector::YAxisVector))),
			Swap(Turned(Move, Swap(FVector::ZAxisVector))), FVector::ZeroVector));
		Placed[Index] = FTransform(Change.GetRotation() * At.GetRotation(), Swap(Joints[Index]) * Units, Change.GetScale3D() * At.GetScale3D());
	}
	return Placed;
	};
	TArray<FTransform> Placed = Lay(Pose);
	if (bRears && Blow >= 0.f && bAlive)
	{
		// The hind feet stay where they stood, and the rest goes up over them.
		const TArray<FTransform> Stood = Lay(Calm);
		const int32 Hip = Rig->Bones.IndexOfByPredicate([](const FRig::FBone& Each) { return Each.Name == TEXT("BLu"); });
		const FVector Off = Hip == INDEX_NONE ? FVector::ZeroVector : Placed[Hip].GetLocation() - Stood[Hip].GetLocation();
		for (int32 Index = 0; Index < Placed.Num(); ++Index)
		{
			if (Rig->Bones[Index].Name.ToString().StartsWith(TEXT("BL")) || Rig->Bones[Index].Name.ToString().StartsWith(TEXT("BR")))
			{
				Placed[Index] = Stood[Index];
			}
			else
			{
				Placed[Index].AddToTranslation(-Off);
			}
		}
	}
	if (bFolk)
	{
		// People walk and stand as people were recorded doing, with gestures of their own laid over it.
		const float Pace = AshenStroll::Stride() * Height;
		Act.Time += DeltaTime * Tempo;
		// The walk was recorded at a brisk march. A stroll is the same walk with shorter steps, taken no slower.
		Act.Moving = FMath::FInterpTo(Act.Moving, Speed > 6.f ? FMath::Clamp(0.17f + Speed / 420.f, 0.f, 0.85f) : 0.f, DeltaTime, 6.f);
		Act.Phase = FMath::Frac(Act.Phase + Speed * DeltaTime / FMath::Max(Pace * FMath::Max(Act.Moving, 0.17f), 1.f));
		Act.Gesture = Style % AshenStroll::Gestures;
		Act.Through = Blow >= 0.f ? Blow / AshenStroll::GestureSeconds : -1.f;
		Act.Aside = FMath::FInterpTo(Act.Aside, Gaze.X, DeltaTime, 3.2f);
		Act.Up = FMath::FInterpTo(Act.Up, Gaze.Y, DeltaTime, 3.2f);
		TArray<TPair<FName, FTransform>> Known;
		for (const TPair<FName, FTransform>& Each : Rest)
		{
			if (Each.Key != NAME_None)
			{
				Known.Add(Each);
			}
		}
		TMap<FName, FTransform> Person;
		if (AshenStroll::Pose(Act, Known, Person))
		{
			for (int32 Index = 0; Index < Placed.Num(); ++Index)
			{
				if (const FTransform* Stands = Person.Find(Rest[Index].Key))
				{
					Placed[Index] = *Stands;
				}
			}
		}
	}
	TMap<const FHeld*, FTransform> Swung;
	if (Struck > 0.001f)
	{
		Swing(Through, Struck, Placed, Swung);
	}
	for (int32 Index = 0; Index < Placed.Num(); ++Index)
	{
		if (Rest[Index].Key == NAME_None)
		{
			continue;
		}
		if (bRides && (Rig->Bones[Index].Name.ToString().StartsWith(TEXT("th")) || Rig->Bones[Index].Name.ToString().StartsWith(TEXT("sh")) || Rig->Bones[Index].Name.ToString().StartsWith(TEXT("ft"))))
		{
			// The horse has its legs: these are drawn up to nothing at the waist.
			Placed[Index] = FTransform(FQuat::Identity, Placed[0].GetLocation() + FVector(0.f, -4.f, -4.f), FVector(0.001));
		}
		Mesh->SetBoneTransformByName(Rest[Index].Key, Placed[Index], EBoneSpaces::ComponentSpace);
		Now.Add(Rest[Index].Key, Placed[Index]);
	}
	if (bTail && Mesh->GetSkinnedAsset())
	{
		// What it has for legs trails after it and sways.
		const FReferenceSkeleton& Skeleton = Mesh->GetSkinnedAsset()->GetRefSkeleton();
		FTransform Above = Mesh->GetBoneTransformByName(TEXT("torso"), EBoneSpaces::ComponentSpace);
		const float Going = FMath::Clamp(GetOwner()->GetVelocity().Size2D() / 300.f, 0.f, 1.f);
		for (int32 Link = 0; Link < 3; ++Link)
		{
			const FName Bone(*FString::Printf(TEXT("tl%d"), Link));
			const int32 Found = Skeleton.FindBoneIndex(Bone);
			if (Found == INDEX_NONE)
			{
				break;
			}
			FTransform Here = Skeleton.GetRefBonePose()[Found] * Above;
			const float Back = 0.10f + Going * 0.26f + 0.13f * FMath::Sin(Time * 2.3f - Link * 1.1f) * (1.f + Link * 0.35f), Side = 0.15f * FMath::Sin(Time * 1.7f - Link * 1.2f) * (1.f + Link * 0.4f);
			Here.SetRotation((FQuat(FVector::XAxisVector, -Back) * FQuat(FVector::YAxisVector, Side) * Here.GetRotation()).GetNormalized());
			Mesh->SetBoneTransformByName(Bone, Here, EBoneSpaces::ComponentSpace);
			Above = Here;
		}
	}
	Mesh->RefreshBoneTransforms();
	for (const FHeld& Each : Held)
	{
		const FTransform* Bone = Now.Find(Each.Bone);
		const TPair<FName, FTransform>* Was = Rest.FindByPredicate([&Each](const TPair<FName, FTransform>& One) { return One.Key == Each.Bone; });
		if (Each.Piece.IsValid() && Bone && Was)
		{
			const FTransform* By = Swung.Find(&Each);
			Each.Piece->SetRelativeTransform(By ? *By : Each.At * (Was->Value.Inverse() * *Bone));
		}
	}
	if (!bFolk)
	{
		for (UPoseableMeshComponent* Each : Others)
		{
			Each->SetRelativeTransform(Mesh->GetRelativeTransform());
			for (const TPair<FName, FTransform>& Bone : Now)
			{
				Each->SetBoneTransformByName(Bone.Key, Bone.Value, EBoneSpaces::ComponentSpace);
			}
			Each->RefreshBoneTransforms();
		}
	}
	if (bFolk)
	{
		const FTransform* HeadNow = Now.Find(TEXT("head"));
		const TPair<FName, FTransform>* HeadRest = Rest.FindByPredicate([](const TPair<FName, FTransform>& Each) { return Each.Key == TEXT("head"); });
		const FTransform WithHead = HeadNow && HeadRest ? HeadRest->Value.Inverse() * *HeadNow : FTransform::Identity;
		for (UPoseableMeshComponent* Each : Others)
		{
			// Hair and brows go with the head.
			const FString File = Each->GetSkinnedAsset() ? Each->GetSkinnedAsset()->GetName() : FString();
			const bool bHair = File.StartsWith(TEXT("k"));
			FTransform Hat;
			const bool bHat = AshenWear::HatFit(File, Hat);
			for (const TPair<FName, FTransform>& Bone : Rest)
			{
				if (const FTransform* Stands = Now.Find(Bone.Key))
				{
					Each->SetBoneTransformByName(Bone.Key, bHair || bHat ? Bone.Value * Hat * WithHead : *Stands, EBoneSpaces::ComponentSpace);
				}
			}
			Each->RefreshBoneTransforms();
		}
		for (UStaticMeshComponent* Each : Loose)
		{
			Each->SetRelativeTransform(bFullHair && HeadRest && Each->GetStaticMesh() ? AshenWear::Swell(Each->GetStaticMesh()->GetName(), HeadRest->Value.GetLocation()) * WithHead : WithHead);
		}
		for (int32 Side = 0; Side < Palms.Num(); ++Side)
		{
			const FTransform* Wrist = Now.Find(Side == 0 ? TEXT("hdL") : TEXT("hdR"));
			const FTransform* Elbow = Now.Find(Side == 0 ? TEXT("faL") : TEXT("faR"));
			if (Wrist && Elbow)
			{
				// Thumbs forward as arms hang, and outward as a hand is opened.
				const FVector Thumb = FMath::Lerp(FVector(0.0, 1.0, 0.25), FVector(Side == 0 ? 0.8 : -0.8, 0.05, 0.6), Act.Raised[Side]).GetSafeNormal();
				Palms[Side]->SetRelativeLocationAndRotation(Wrist->GetLocation(),
					FRotationMatrix::MakeFromZX(Thumb, (Wrist->GetLocation() - Elbow->GetLocation()).GetSafeNormal()).Rotator());
			}
		}
		return;
	}

	if (bRides)
	{
		// It goes where the horse goes.
		return;
	}
	if (Rider && Rider->Mesh && !Placed.IsEmpty() && !Rest.IsEmpty())
	{
		// The withers rise and dip as it runs.
		const FVector Withers(0.f, 50.f, 107.f);
		const FTransform Moved = Rest[0].Value.Inverse() * Placed[0];
		Rider->Mesh->SetRelativeLocation(FVector(0.f, 50.f, 34.f) + Moved.TransformPosition(Withers) - Withers);
	}

	// Rocked back by a hit; those with no fall of their own keel over.
	// It gathers speed as it goes over, and comes to rest lying on the floor rather than half under it.
	const float Fall = !bAlive && bTopples ? FMath::Square(FMath::Min(DeadFor * 1.8f, 1.f)) : 0.f;
	Rocked = FMath::Lerp(Rocked, bAlive ? Hurt : 0.f, 1.f - FMath::Exp(-22.f * DeltaTime));
	Leaned = FMath::Lerp(Leaned, bAlive ? Thrown : 0.f, 1.f - FMath::Exp(-20.f * DeltaTime));
	// Struck, it rocks back; striking, its weight goes back and then through.
	const float Flinch = Rocked * 8.f - Leaned * 7.f;
	const float Rest3D = Lie * Mesh->GetRelativeScale3D().Z;
	// Rolling, it turns about its middle and not about its feet.
	const float Turned_ = bAlive ? FMath::DegreesToRadians(Spin) : 0.f, Waist = 34.f * Mesh->GetRelativeScale3D().Z;
	Mesh->SetRelativeLocationAndRotation(Stand + FVector(Leaned * 13.f * Mesh->GetRelativeScale3D().Z, FMath::Sin(Turned_) * Waist, Fall * (Rest3D - Hover) + (1.f - FMath::Cos(Turned_)) * Waist),
		FQuat(FRotator(Flinch + Fall * FallPitch, 0.f, (bRolls ? Fall * 90.f : 0.f) + (bAlive ? Spin : 0.f))) * FQuat(FRotator(0.f, -90.f, 0.f)));
}

void UAshenMonsterBody::Swing(float Even, float Strong, TArray<FTransform>& Placed, TMap<const FHeld*, FTransform>& Swung)
{
	auto Find = [this](std::initializer_list<const TCHAR*> Names)
	{
		for (const TCHAR* Name : Names)
		{
			const int32 At = Rig->Bones.IndexOfByPredicate([Name](const FRig::FBone& Each) { return Each.Name == Name; });
			if (At != INDEX_NONE)
			{
				return At;
			}
		}
		return int32(INDEX_NONE);
	};
	const int32 Torso = Find({ TEXT("torso") }), Head = Find({ TEXT("head"), TEXT("headb") });
	const int32 Upper[2] = { Find({ TEXT("uaL"), TEXT("FLua") }), Find({ TEXT("uaR"), TEXT("FRua") }) }, Fore[2] = { Find({ TEXT("faL"), TEXT("FLfa") }), Find({ TEXT("faR"), TEXT("FRfa") }) };
	if (Torso == INDEX_NONE || Upper[0] == INDEX_NONE || Upper[1] == INDEX_NONE || Fore[0] == INDEX_NONE || Fore[1] == INDEX_NONE)
	{
		return;
	}
	// Turns a bone and all that hangs from it about its own joint. The legs stay under a turning waist.
	const auto TurnAbout = [this, &Placed](int32 Bone, const FQuat& By)
	{
		const FVector Pivot = Placed[Bone].GetLocation();
		for (int32 Index = Bone; Index < Placed.Num(); ++Index)
		{
			int32 Up = Index;
			while (Up != INDEX_NONE && Up != Bone)
			{
				Up = Rig->Bones[Up].Parent;
			}
			const FString Name = Rig->Bones[Index].Name.ToString();
			if (Up == Bone && !(Name.StartsWith(TEXT("th")) || Name.StartsWith(TEXT("sh")) || Name.StartsWith(TEXT("ft")) || Name.StartsWith(TEXT("BL")) || Name.StartsWith(TEXT("BR"))))
			{
				Placed[Index].SetLocation(Pivot + By.RotateVector(Placed[Index].GetLocation() - Pivot));
				Placed[Index].SetRotation(By * Placed[Index].GetRotation());
			}
		}
	};

	// Degrees: the upper arm raised forward from hanging and out to its own side, the elbow bent on from there, the weapon
	// (0 down, 90 forward, 180 up) and how far it is out; then the waist's turn and its bow.
	struct FKey { float Time, Raise, Out, Elbow, Point, Wide, Twist, Bow; };
	static const FKey Chop[] = { { 0.f, 60, 10, 60, 165, 10, 6, 0 }, { 0.32f, 158, 14, 72, 232, 18, 24, -9 }, { 0.52f, 64, -14, 10, 98, -14, -18, 17 }, { 0.72f, 30, -28, 12, 52, -34, -26, 20 }, { 1.f, 22, -12, 24, 95, -10, -6, 4 } };
	static const FKey Sweep[] = { { 0.f, 50, 40, 50, 120, 50, 12, 0 }, { 0.32f, 84, 84, 58, 118, 138, 36, -4 }, { 0.52f, 78, 4, 8, 92, 4, -10, 9 }, { 0.72f, 70, -56, 20, 86, -78, -36, 11 }, { 1.f, 36, -26, 32, 100, -30, -10, 3 } };
	static const FKey Thrust[] = { { 0.f, 12, 8, 72, 94, 4, 8, 0 }, { 0.32f, -34, 14, 112, 93, 6, 30, -4 }, { 0.52f, 74, -6, 6, 92, -4, -22, 14 }, { 0.72f, 60, -5, 16, 93, -4, -18, 11 }, { 1.f, 20, 4, 56, 98, 0, -2, 2 } };
	static const FKey Slam[] = { { 0.f, 60, 14, 30, 120, 0, 0, 0 }, { 0.32f, 166, 16, 34, 200, 0, 0, -16 }, { 0.52f, 58, 5, 8, 80, 0, 0, 24 }, { 0.72f, 40, 6, 8, 60, 0, 0, 30 }, { 1.f, 20, 10, 18, 60, 0, 0, 6 } };
	static const FKey Cast[] = { { 0.f, 40, 10, 45, 176, 6, 4, 0 }, { 0.32f, 34, 18, 88, 194, 10, 20, -7 }, { 0.52f, 88, 0, 8, 138, 0, -12, 10 }, { 0.72f, 82, 0, 12, 144, 0, -10, 8 }, { 1.f, 48, 6, 36, 172, 4, 0, 1 } };
	static const FKey Aim[] = { { 0.f, 70, -4, 16, 92, 0, 0, 0 }, { 0.32f, 84, -8, 8, 92, 0, 0, 0 }, { 0.52f, 88, -8, 12, 97, 0, 0, -4 }, { 0.72f, 84, -8, 10, 93, 0, 0, -1 }, { 1.f, 60, -4, 20, 92, 0, 0, 0 } };
	static const FKey Draw[] = { { 0.f, 80, -24, 10, 0, 0, 0, 0 }, { 0.32f, 78, 58, -104, 0, 0, 0, 0 }, { 0.44f, 78, 62, -106, 0, 0, 0, 0 }, { 0.62f, 74, 82, -50, 0, 0, 0, 0 }, { 1.f, 40, 20, 20, 0, 0, 0, 0 } };

	const auto Is = [this](std::initializer_list<const TCHAR*> Kinds) { for (const TCHAR* Each : Kinds) { if (HeldKind == Each) { return true; } } return false; };
	const bool bBow = Is({ TEXT("lb"), TEXT("sb"), TEXT("wb") }), bCrossbow = Is({ TEXT("xb") }), bCasts = Is({ TEXT("st"), TEXT("sk"), TEXT("wd") });
	const bool bLong = Is({ TEXT("gs"), TEXT("ga"), TEXT("gm"), TEXT("sc"), TEXT("sp"), TEXT("hl") }), bFists = HeldKind.IsEmpty();
	const FKey* Keys = bBow || bCrossbow ? Aim : bCasts ? Cast : Is({ TEXT("sp"), TEXT("hl") }) ? (Style % 3 == 2 ? Sweep : Thrust) : Is({ TEXT("dg") }) ? (Style % 2 ? Chop : Thrust)
		: Is({ TEXT("sc") }) ? Sweep : bFists ? (Style % 3 == 2 ? Sweep : Slam) : (Style % 2 ? Sweep : Chop);
	const bool bSweeps = Keys == Sweep;

	const auto At = [Even](const FKey* Row, float FKey::* Value)
	{
		int32 B = 1;
		while (B < 4 && Even > Row[B].Time)
		{
			++B;
		}
		const int32 A = B - 1;
		const float Span = Row[B].Time - Row[A].Time, U = FMath::Clamp((Even - Row[A].Time) / Span, 0.f, 1.f), U2 = U * U, U3 = U2 * U;
		// It hangs at the top and is quickest as it lands.
		static const float Carry[] = { 0.f, 0.12f, 1.f, 0.6f, 0.f };
		const auto Slope = [Row, Value](int32 Key) { return Key == 0 || Key == 4 ? 0.f : (Row[Key + 1].*Value - Row[Key - 1].*Value) * Carry[Key] / (Row[Key + 1].Time - Row[Key - 1].Time); };
		return Row[A].*Value * (2.f * U3 - 3.f * U2 + 1.f) + Slope(A) * (U3 - 2.f * U2 + U) * Span + Row[B].*Value * (3.f * U2 - 2.f * U3) + Slope(B) * (U3 - U2) * Span;
	};
	// The mesh faces +Y, its right hand at -X: a raise is a turn about X, a turn about Z carries what is ahead out to the right.
	const auto Way = [](float Raise, float Out) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Out)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Raise)); };
	const FVector Down(0.0, 0.0, -1.0);

	const float Mirror = bBow ? -1.f : 1.f;
	const FQuat Waist = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Strong * Mirror * (bBow ? 40.f * FMath::SmoothStep(0.05f, 0.3f, Even) * (1.f - FMath::SmoothStep(0.7f, 1.f, Even)) : At(Keys, &FKey::Twist))))
		* FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-Strong * At(Keys, &FKey::Bow)));
	TurnAbout(Torso, Waist);
	if (Head != INDEX_NONE)
	{
		// The eyes stay on the prey.
		TurnAbout(Head, FQuat::Slerp(FQuat::Identity, Waist.Inverse(), 0.75f));
	}

	const auto Pose = [&](int32 Side, const FKey* Row, float Share)
	{
		const float Hand = Side == 1 ? 1.f : -1.f;
		const float Raise = At(Row, &FKey::Raise) * Share, Out = At(Row, &FKey::Out) * Share * Hand, Elbow = At(Row, &FKey::Elbow) * Share;
		const FQuat Up = Way(Raise, Out);
		const FVector Hangs = (Placed[Fore[Side]].GetLocation() - Placed[Upper[Side]].GetLocation()).GetSafeNormal();
		TurnAbout(Upper[Side], Up * FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Hangs, Down), Share));
		const FVector Lies = (Placed[Fore[Side]].GetRotation() * Rest[Fore[Side]].Value.GetRotation().Inverse()).RotateVector(Down);
		// A negative bend folds the forearm in across the chest.
		const FQuat Bent = Elbow < 0.f ? FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Elbow * Hand)) * Up : Way(Raise + Elbow, Out);
		TurnAbout(Fore[Side], Bent * FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Up.UnrotateVector(Lies), Down), Share) * Up.Inverse());
	};
	const int32 Main = bBow ? 0 : 1;
	Pose(Main, Keys, Strong);
	if (Keys == Slam)
	{
		Pose(0, Slam, Strong);
	}
	else if (bBow)
	{
		Pose(1, Draw, Strong);
	}

	for (const FHeld& Each : Held)
	{
		const int32 Bone = Rest.IndexOfByPredicate([&Each](const TPair<FName, FTransform>& One) { return One.Key == Each.Bone; });
		if (Each.bShield || Bone == INDEX_NONE)
		{
			continue;
		}
		const FTransform Carried = Rest[Bone].Value.Inverse() * Placed[Bone];
		const FTransform Lies = Each.At * Carried;
		const FVector Fist = Carried.TransformPosition(Each.Fist);
		const float Point = At(Keys, &FKey::Point), Wide = At(Keys, &FKey::Wide);
		const FVector Along = bBow ? FVector(0.0, 0.08, 1.0) : Way(Point, Wide).RotateVector(Down);
		const FVector Edge = bBow || bCrossbow ? FVector(-1.0, 0.0, 0.0) : bSweeps ? FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Wide)).RotateVector(FVector::XAxisVector) : Way(Point - 90.f, Wide).RotateVector(Down);
		const FQuat Meant = FQuat::Slerp(Lies.GetRotation(), FRotationMatrix::MakeFromZX(Along.GetSafeNormal(), Edge).ToQuat(), Strong);
		Swung.Add(&Each, FTransform(Meant, Fist + Meant.RotateVector(Lies.GetRotation().UnrotateVector(Lies.GetLocation() - Fist)), Lies.GetScale3D()));
		if (bLong || bCrossbow)
		{
			// The other hand takes hold of the haft too.
			const float Down2 = HeldKind == TEXT("gs") ? -13.f : bCrossbow || HeldKind == TEXT("sp") || HeldKind == TEXT("hl") ? 30.f : -27.f;
			const FVector Shoulder = Placed[Upper[0]].GetLocation(), Elbow = Placed[Fore[0]].GetLocation();
			const FVector Lower = (Placed[Fore[0]].GetRotation() * Rest[Fore[0]].Value.GetRotation().Inverse()).RotateVector(Down);
			const double First = FVector::Dist(Shoulder, Elbow), Second = First * 1.12;
			const FVector Goal = Fist + Meant.GetAxisZ() * Down2;
			const FVector Toward = (Goal - Shoulder).GetSafeNormal();
			const double Far = FMath::Clamp(FVector::Dist(Goal, Shoulder), FMath::Abs(First - Second) + 1.0, First + Second - 1.0);
			const double Cos = FMath::Clamp((First * First + Far * Far - Second * Second) / (2.0 * First * Far), -1.0, 1.0);
			FVector Pole(0.6, -0.3, -0.7);
			Pole = (Pole - Toward * FVector::DotProduct(Pole, Toward)).GetSafeNormal();
			const FVector Bend = Shoulder + (Toward * Cos + Pole * FMath::Sqrt(1.0 - Cos * Cos)) * First;
			const FQuat One = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(Elbow - Shoulder, Bend - Shoulder), Strong);
			TurnAbout(Upper[0], One);
			TurnAbout(Fore[0], FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(One.RotateVector(Lower), Shoulder + Toward * Far - Bend), Strong));
		}
	}
}
