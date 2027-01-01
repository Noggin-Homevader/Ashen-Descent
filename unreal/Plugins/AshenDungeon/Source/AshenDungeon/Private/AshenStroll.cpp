#include "AshenStroll.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	struct FLink { const TCHAR* Own; const TCHAR* Parent; const TCHAR* From; const TCHAR* OwnNext; const TCHAR* FromNext; };
	const FLink Links[] = {
		{ TEXT("torso"), nullptr, TEXT("spine_03"), nullptr, nullptr }, { TEXT("head"), TEXT("torso"), TEXT("head"), nullptr, nullptr },
		{ TEXT("uaL"), TEXT("torso"), TEXT("upperarm_l"), TEXT("faL"), TEXT("lowerarm_l") }, { TEXT("faL"), TEXT("uaL"), TEXT("lowerarm_l"), TEXT("hdL"), TEXT("hand_l") }, { TEXT("hdL"), TEXT("faL"), nullptr, nullptr, nullptr },
		{ TEXT("uaR"), TEXT("torso"), TEXT("upperarm_r"), TEXT("faR"), TEXT("lowerarm_r") }, { TEXT("faR"), TEXT("uaR"), TEXT("lowerarm_r"), TEXT("hdR"), TEXT("hand_r") }, { TEXT("hdR"), TEXT("faR"), nullptr, nullptr, nullptr },
		{ TEXT("thL"), TEXT("torso"), TEXT("thigh_l"), TEXT("shL"), TEXT("calf_l") }, { TEXT("shL"), TEXT("thL"), TEXT("calf_l"), TEXT("ftL"), TEXT("foot_l") }, { TEXT("ftL"), TEXT("shL"), TEXT("foot_l"), nullptr, nullptr },
		{ TEXT("thR"), TEXT("torso"), TEXT("thigh_r"), TEXT("shR"), TEXT("calf_r") }, { TEXT("shR"), TEXT("thR"), TEXT("calf_r"), TEXT("ftR"), TEXT("foot_r") }, { TEXT("ftR"), TEXT("shR"), TEXT("foot_r"), nullptr, nullptr } };

	/** The recorded figure: only the bones that lead to one that is copied. */
	struct FTeacher
	{
		TStrongObjectPtr<UAnimSequence> Stand, Walk;
		struct FBone { int32 Parent = INDEX_NONE; int32 In = INDEX_NONE; FTransform Local; bool bMoves = false; };
		TArray<FBone> Bones;
		TArray<FTransform> Rest;
		TMap<FName, int32> Named;
		float Covers = 130.f;
		bool bReady = false;

		void Sample(float Time, float Phase, float Moving, TArray<FTransform>& Out) const
		{
			const FAnimExtractContext A(static_cast<double>(FMath::Fmod(Time, Stand->GetPlayLength()))), B(static_cast<double>(Phase * Walk->GetPlayLength()));
			Out.SetNum(Bones.Num());
			for (int32 Index = 0; Index < Bones.Num(); ++Index)
			{
				const FBone& Bone = Bones[Index];
				FTransform Is = Bone.Local;
				if (Bone.In != INDEX_NONE)
				{
					FTransform S = Bone.Local, W = Bone.Local;
					Stand->GetBoneTransform(S, FSkeletonPoseBoneIndex(Bone.In), A, false);
					if (Moving > 0.01f)
					{
						Walk->GetBoneTransform(W, FSkeletonPoseBoneIndex(Bone.In), B, false);
						S.SetRotation(FQuat::Slerp(S.GetRotation(), W.GetRotation(), Moving));
						S.SetTranslation(FMath::Lerp(S.GetTranslation(), W.GetTranslation(), Moving));
					}
					Is.SetRotation(S.GetRotation().GetNormalized());
					// Only the hips travel; the rest keep their own lengths. The ground they cover is the walker's affair.
					if (Bone.bMoves)
					{
						Is.SetTranslation(S.GetTranslation());
					}
				}
				Out[Index] = Bone.Parent == INDEX_NONE ? Bone.Local : Is * Out[Bone.Parent];
			}
		}

		FTeacher()
		{
			USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			Stand.Reset(LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet));
			Walk.Reset(LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"), nullptr, LOAD_NoWarn | LOAD_Quiet));
			if (!Body || !Stand.IsValid() || !Walk.IsValid() || !Stand->GetSkeleton() || Stand->GetPlayLength() < 0.1f || Walk->GetPlayLength() < 0.1f)
			{
				UE_LOG(LogTemp, Warning, TEXT("Ashen: the townsfolk have no walk to copy"));
				return;
			}
			const FReferenceSkeleton& Has = Body->GetRefSkeleton(), & Known = Stand->GetSkeleton()->GetReferenceSkeleton();
			TSet<int32> Wanted;
			for (const FLink& Link : Links)
			{
				for (const TCHAR* Name : { Link.From, Link.FromNext, TEXT("pelvis") })
				{
					for (int32 Bone = Name ? Has.FindBoneIndex(Name) : INDEX_NONE; Bone != INDEX_NONE; Bone = Has.GetParentIndex(Bone))
					{
						Wanted.Add(Bone);
					}
				}
			}
			TMap<int32, int32> Place;
			for (int32 Bone = 0; Bone < Has.GetNum(); ++Bone)
			{
				if (!Wanted.Contains(Bone))
				{
					continue;
				}
				FBone& Mine = Bones.AddDefaulted_GetRef();
				const int32* Above = Place.Find(Has.GetParentIndex(Bone));
				Mine.Parent = Above ? *Above : INDEX_NONE;
				Mine.In = Known.FindBoneIndex(Has.GetBoneName(Bone));
				Mine.Local = Has.GetRefBonePose()[Bone];
				Mine.bMoves = Has.GetBoneName(Bone) == TEXT("pelvis");
				Place.Add(Bone, Bones.Num() - 1);
				Named.Add(Has.GetBoneName(Bone), Bones.Num() - 1);
				Rest.Add(Mine.Parent == INDEX_NONE ? Mine.Local : Mine.Local * Rest[Mine.Parent]);
			}
			// How fast a planted foot goes back under the body is how fast the walk goes forward.
			const int32 Foot = Named.FindRef(TEXT("foot_l"));
			TArray<FTransform> Is;
			TArray<FVector> Went;
			constexpr int32 Looks = 48;
			for (int32 Look = 0; Look < Looks; ++Look)
			{
				Sample(0.f, float(Look) / Looks, 1.f, Is);
				Went.Add(Is[Foot].GetLocation());
			}
			double Least = MAX_dbl, Sum = 0.0;
			for (const FVector& Each : Went)
			{
				Least = FMath::Min(Least, Each.Z);
			}
			int32 Down = 0;
			for (int32 Look = 0; Look < Looks; ++Look)
			{
				const FVector Moved = Went[(Look + 1) % Looks] - Went[Look];
				if (Went[Look].Z < Least + 2.5 && Moved.Y < 0.0)
				{
					Sum -= Moved.Y;
					++Down;
				}
			}
			Covers = Down ? FMath::Clamp(static_cast<float>(Sum / Down * Looks), 60.f, 700.f) : Covers;
			bReady = true;
			UE_LOG(LogTemp, Log, TEXT("Ashen: townsfolk walk %.0f cm to the pair of steps, %.2f s"), Covers, Walk->GetPlayLength());
		}

		static const FTeacher& Of()
		{
			static FTeacher One;
			return One;
		}
	};

	/** An arm's two ways, as right (away from the body), forward and up; how much the hand beats time. */
	struct FReach { FVector Upper, Fore; float Beat; };
	struct FGesture { bool bLeft, bRight; FReach Arm; float Nod; };
	const FGesture Acts[AshenStroll::Gestures] = {
		// One open hand, making a point.
		{ false, true, { FVector(0.22, 0.24, -0.94), FVector(-0.05, 0.92, 0.18), 1.f }, 3.f },
		// Both hands a little apart, telling a story.
		{ true, true, { FVector(0.20, 0.16, -0.96), FVector(0.05, 0.94, 0.02), 0.8f }, 2.f },
		// A nod, the hands left where they hang.
		{ false, false, { FVector::ZeroVector, FVector::ZeroVector, 0.f }, 11.f },
		// Hand to the chin, thinking it over.
		{ false, true, { FVector(-0.05, 0.52, -0.85), FVector(-0.36, 0.36, 0.86), 0.1f }, -4.f },
		// Palms turned out: who can say?
		{ true, true, { FVector(0.34, 0.10, -0.93), FVector(0.55, 0.78, 0.26), 0.25f }, -5.f },
		// A hand on the hip.
		{ true, false, { FVector(0.62, -0.30, -0.72), FVector(-0.66, 0.36, -0.62), 0.f }, 2.f } };
}

float AshenStroll::Stride()
{
	return FTeacher::Of().Covers;
}

bool AshenStroll::Pose(FAct& Act, const TArray<TPair<FName, FTransform>>& Rest, TMap<FName, FTransform>& Out)
{
	const FTeacher& Teacher = FTeacher::Of();
	if (!Teacher.bReady)
	{
		return false;
	}
	TArray<FTransform> Is;
	Teacher.Sample(Act.Time, Act.Phase, Act.Moving, Is);
	TMap<FName, const FTransform*> Own;
	for (const TPair<FName, FTransform>& Each : Rest)
	{
		Own.Add(Each.Key, &Each.Value);
	}
	const float Whole = Act.Through, In = FMath::SmoothStep(0.f, 0.17f, Whole) * (1.f - FMath::SmoothStep(0.76f, 1.f, Whole));
	const float Share = Whole >= 0.f ? In * (1.f - 0.65f * Act.Moving) : 0.f;
	const FGesture& Gesture = Acts[FMath::Clamp(Act.Gesture, 0, Gestures - 1)];
	TMap<FName, FQuat> Turns;
	for (const FLink& Link : Links)
	{
		const FTransform* const* Mine = Own.Find(Link.Own);
		if (!Mine)
		{
			continue;
		}
		FQuat Turn;
		if (Link.From)
		{
			const int32 From = Teacher.Named.FindRef(Link.From);
			Turn = Is[From].GetRotation() * Teacher.Rest[From].GetRotation().Inverse();
			if (Link.OwnNext && Own.Contains(Link.OwnNext))
			{
				const int32 Next = Teacher.Named.FindRef(Link.FromNext);
				Turn = Turn * FQuat::FindBetweenVectors(Own[Link.OwnNext]->GetLocation() - (*Mine)->GetLocation(), Teacher.Rest[Next].GetLocation() - Teacher.Rest[From].GetLocation());
			}
		}
		else
		{
			// The hand keeps in line with its forearm.
			Turn = Turns.FindRef(Link.Parent);
		}
		const FString Name(Link.Own);
		if (Name == TEXT("head"))
		{
			const float Nod = Share * Gesture.Nod * (0.4f + 0.6f * FMath::Square(FMath::Sin(Whole * UE_PI * 3.f)));
			// The figure faces +Y: down is a turn that takes +Z toward +Y.
			Turn = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Act.Aside)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Act.Up - Nod)) * Turn;
		}
		const bool bUpper = Name.StartsWith(TEXT("ua")), bFore = Name.StartsWith(TEXT("fa"));
		if (bUpper || bFore)
		{
			const bool bLeft = Name.EndsWith(TEXT("L"));
			const float Much = (bLeft ? Gesture.bLeft : Gesture.bRight) ? Share : 0.f;
			Act.Raised[bLeft ? 0 : 1] = Much;
			if (Much > 0.001f && Own.Contains(Link.OwnNext))
			{
				FVector Way = bUpper ? Gesture.Arm.Upper : Gesture.Arm.Fore;
				if (bFore)
				{
					// The hands move with the words, never quite together.
					const float Beat = Gesture.Arm.Beat, At = Act.Time * 5.1f + (bLeft ? 0.9f : 0.f);
					Way += FVector(0.13 * FMath::Sin(At * 0.61f), 0.0, 0.20 * FMath::Sin(At) + 0.08 * FMath::Sin(At * 1.73f)) * Beat;
				}
				const FVector Meant = FVector((bLeft ? 1.0 : -1.0) * Way.X, Way.Y, Way.Z).GetSafeNormal();
				const FVector Has = Turn.RotateVector(Own[Link.OwnNext]->GetLocation() - (*Mine)->GetLocation()).GetSafeNormal();
				Turn = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Has, Meant), Much) * Turn;
			}
		}
		FVector At;
		if (Link.Parent)
		{
			const FTransform* Above = Out.Find(Link.Parent);
			if (!Above)
			{
				continue;
			}
			At = Above->GetLocation() + Turns[Link.Parent].RotateVector((*Mine)->GetLocation() - Own[Link.Parent]->GetLocation());
		}
		else
		{
			const int32 Hips = Teacher.Named.FindRef(TEXT("pelvis"));
			const double Size = (*Mine)->GetLocation().Z / FMath::Max(Teacher.Rest[Hips].GetLocation().Z, 1.0);
			At = (*Mine)->GetLocation() + (Is[Hips].GetLocation() - Teacher.Rest[Hips].GetLocation()) * Size;
		}
		Turns.Add(Link.Own, Turn);
		Out.Add(Link.Own, FTransform(Turn * (*Mine)->GetRotation(), At, (*Mine)->GetScale3D()));
	}
	return true;
}
