#include "AshenWear.h"

#include "AshenDyes.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

USkeletalMesh* AshenWear::FindPart(const FString& Name)
{
	// The first import nested its files one folder deeper than the later ones.
	for (const FString& Path : { FString::Printf(TEXT("/Game/AshenDescent/Heroes/%s/%s.%s"), *Name, *Name, *Name),
		FString::Printf(TEXT("/Game/AshenDescent/Heroes/%s/%s/SkeletalMeshes/%s.%s"), *Name, *Name, *Name, *Name) })
	{
		if (USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Mesh;
		}
	}
	return nullptr;
}

UStaticMesh* AshenWear::FindHat(const FString& Name)
{
	return !Name.StartsWith(TEXT("ae")) ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/Hats/%s/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void AshenWear::PaintHat(UStaticMeshComponent* Hat)
{
	if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_Glove.M_Glove"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Hat->SetMaterial(0, UMaterialInstanceDynamic::Create(Paint, Hat));
	}
}

TArray<FString> AshenWear::Masked(const TArray<FString>& Outfit)
{
	TArray<FString> Out;
	for (const FString& Each : Outfit)
	{
		const TCHAR* Mask = Each == TEXT("aemask") ? TEXT("aemask_low") : Each == TEXT("aeplague") ? TEXT("aemask_beak") : nullptr;
		if (Mask && AshenWear::FindHat(Mask))
		{
			Out.Append({ TEXT("aehood"), Mask });
		}
		else
		{
			Out.Add(Each);
		}
	}
	return Out;
}

UStaticMesh* AshenWear::FindLoose(const FString& Name)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/%s/%s/StaticMeshes/%s.%s"), *Name, *Name, *Name, *Name),
		nullptr, LOAD_NoWarn | LOAD_Quiet);
}

UStaticMesh* AshenWear::FindFine(const FString& Name)
{
	const bool bHead = Name.Len() == 3 && (Name.StartsWith(TEXT("hm")) || Name.StartsWith(TEXT("hf")));
	if (!Name.StartsWith(TEXT("k")) && !bHead)
	{
		return nullptr;
	}
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/Fine/%s_fine/StaticMeshes/%s_fine.%s_fine"), *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

FString AshenWear::Womans(const FString& Name)
{
	FString Cut = Name;
	if (Name.StartsWith(TEXT("hbm")))
	{
		Cut = TEXT("hbf_under");
	}
	else if (Name == TEXT("hcm"))
	{
		Cut = TEXT("hcf");
	}
	else if (Name.StartsWith(TEXT("hm")))
	{
		Cut = TEXT("hf") + Name.Mid(2);
	}
	else if (Name.StartsWith(TEXT("kem")))
	{
		Cut = TEXT("kef") + Name.Mid(3);
	}
	else if (Name.StartsWith(TEXT("a")))
	{
		const FString Stem = Name.EndsWith(TEXT("_mage")) ? Name.LeftChop(5) : Name;
		Cut = Stem.EndsWith(TEXT("m")) ? Stem.LeftChop(1) + TEXT("f") : Name;
	}
	return Cut == Name || !FindPart(Cut) ? Name : Cut;
}

FString AshenWear::Plain(const FString& Name)
{
	if (Name.StartsWith(TEXT("hbf")) || Name == TEXT("hcf"))
	{
		return Name.Replace(TEXT("hbf"), TEXT("hbm")).Replace(TEXT("hcf"), TEXT("hcm"));
	}
	if (Name.StartsWith(TEXT("hf")))
	{
		return TEXT("hm") + Name.Mid(2);
	}
	if (Name.StartsWith(TEXT("kef")))
	{
		return TEXT("kem") + Name.Mid(3);
	}
	static const TSet<FString> Cuts = { TEXT("acoatf"), TEXT("aleathf"), TEXT("amailf"), TEXT("amarchf"), TEXT("amrobef"), TEXT("amwarf"), TEXT("aplatef"), TEXT("arobef"), TEXT("atabf"), TEXT("awgambf"), TEXT("awhidef"), TEXT("awplatef") };
	return Cuts.Contains(Name) ? Name.LeftChop(1) + TEXT("m") : Name;
}

void AshenWear::Cover(UMeshComponent* Part, const FString& Name, const TArray<FString>& Outfit)
{
	const TCHAR* Fit = TEXT("/Game/AshenDescent/Heroes/Fit");
	UMaterialInterface* Worn = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/MI_%s.MI_%s"), Fit, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInstanceDynamic* Look = Worn ? UMaterialInstanceDynamic::Create(Worn, Part) : nullptr;
	if (!Look)
	{
		return;
	}
	Part->SetMaterial(0, Look);
	if (Name.StartsWith(TEXT("k")))
	{
		return;
	}
	const bool bMantle = Outfit.Contains(TEXT("asmantle")) || Outfit.Contains(TEXT("asshawl")) || Outfit.Contains(TEXT("assmantle"));
	const bool bShoulders = Name == TEXT("asmantle") || Name == TEXT("asshawl") || Name == TEXT("assmantle");
	TArray<FString> Overs = Outfit;
	// Scraps of its own that would tear as the arms move.
	Overs.Insert(TEXT("torn"), 0);
	int32 Covers = 0;
	for (const FString& Over : Overs)
	{
		const bool bHood = Over == TEXT("aehood") || Over == TEXT("aecowl") || Over == TEXT("aemask") || Over == TEXT("aeplague");
		// A mantle lies over a hood's own cape, which is then put away.
		if (Over == Name || Covers >= 8 || (bHood && bShoulders))
		{
			continue;
		}
		const FString Mask = FString::Printf(TEXT("T_%s__%s"), *Name, *Over);
		if (UTexture2D* Covered = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/Cover/%s.%s"), Fit, *Mask, *Mask), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Look->SetTextureParameterValue(*FString::Printf(TEXT("Cover%d"), Covers++), Covered);
		}
	}
	const bool bIsHood = Name == TEXT("aehood") || Name == TEXT("aecowl") || Name == TEXT("aemask") || Name == TEXT("aeplague");
	if (bIsHood && bMantle)
	{
		const FString Mask = FString::Printf(TEXT("T_%s__mantle"), *Name);
		if (UTexture2D* Covered = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/Cover/%s.%s"), Fit, *Mask, *Mask), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Look->SetTextureParameterValue(*FString::Printf(TEXT("Cover%d"), Covers++), Covered);
		}
	}
}

void AshenWear::Colour(UMeshComponent* Part, const FString& InName, const TArray<FString>& InOutfit, const FAshenPalette& Palette)
{
	const FString Name = Plain(InName);
	TArray<FString> Outfit;
	for (const FString& Each : InOutfit)
	{
		Outfit.Add(Plain(Each));
	}
	UMaterialInstanceDynamic* Look = Part ? Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)) : nullptr;
	if (!Look)
	{
		return;
	}
	auto Wears = [&Outfit](std::initializer_list<const TCHAR*> Any)
	{
		for (const TCHAR* Each : Any)
		{
			if (Outfit.Contains(Each))
			{
				return true;
			}
		}
		return false;
	};
	auto Apply = [Look](const FAshenDyes& Dyes)
	{
		Look->SetVectorParameterValue(TEXT("DyeMetal"), Dyes.Metal);
		Look->SetVectorParameterValue(TEXT("DyeCloth"), Dyes.Cloth);
		Look->SetVectorParameterValue(TEXT("DyeLeather"), Dyes.Leather);
		Look->SetVectorParameterValue(TEXT("DyeTrim"), Dyes.Trim);
		if (FLinearColor Own; Look->GetVectorParameterValue(FMaterialParameterInfo(TEXT("MetalC")), Own))
		{
			// The rigid hats have a paint of their own.
			Look->SetVectorParameterValue(TEXT("Cloth"), Dyes.Cloth);
			Look->SetVectorParameterValue(TEXT("Leather"), Dyes.Leather);
			Look->SetVectorParameterValue(TEXT("MetalC"), Dyes.Metal);
			Look->SetVectorParameterValue(TEXT("Trim"), Dyes.Trim);
		}
		Look->SetScalarParameterValue(TEXT("Dyed"), 1.f);
	};
	if (Name.StartsWith(TEXT("k")))
	{
		// Brows are darker than the hair, or the face has none to speak of.
		Look->SetVectorParameterValue(TEXT("Hair"), Name.StartsWith(TEXT("kem"))
			? FMath::Lerp(Palette.Hair * 0.42f, FLinearColor(0.045f, 0.028f, 0.018f), 0.5f) : Palette.Hair);
		return;
	}
	if (Name.StartsWith(TEXT("hbm")) || Name.StartsWith(TEXT("hm")) || Name.StartsWith(TEXT("hbf")) || Name.StartsWith(TEXT("hf")))
	{
		Look->SetVectorParameterValue(TEXT("Skin"), Palette.Skin);
		Look->SetVectorParameterValue(TEXT("Hair"), Palette.Hair);
		return;
	}
	if (Name == TEXT("hcm"))
	{
		// The linen beneath takes the colour of the coat or robe over it, looks like mail under plate, and is a white shirt under a vest.
		FAshenDyes Under = Palette.Legs;
		Under.Metal = Wears({ TEXT("acoatm"), TEXT("amarchm"), TEXT("amrobem"), TEXT("amwarm"), TEXT("amwarm_mage"), TEXT("arobem"), TEXT("awgambm") })
			? Palette.Chest.Cloth
			: Wears({ TEXT("aplatem"), TEXT("awplatem") }) ? Palette.Chest.Metal * 0.5f : FLinearColor(0.42f, 0.39f, 0.34f);
		Apply(Under);
		Look->SetScalarParameterValue(TEXT("Shine"), Wears({ TEXT("aplatem"), TEXT("awplatem") }) ? 0.8f : 0.f);
		return;
	}
	// Beasts' hides, horns and bone keep the colours they grew with.
	if (!Name.StartsWith(TEXT("a")) || Name.StartsWith(TEXT("aepbear")) || Name.StartsWith(TEXT("aepstag")) || Name.StartsWith(TEXT("aepwolf"))
		|| Name == TEXT("aehorns") || Name == TEXT("aebone"))
	{
		if (FLinearColor Own; Name == TEXT("aebone") && Look->GetVectorParameterValue(FMaterialParameterInfo(TEXT("MetalC")), Own))
		{
			// Old bone, bound on with hide.
			Look->SetVectorParameterValue(TEXT("Cloth"), FLinearColor(0.58f, 0.50f, 0.36f));
			Look->SetVectorParameterValue(TEXT("Leather"), FLinearColor(0.09f, 0.045f, 0.025f));
			Look->SetScalarParameterValue(TEXT("Dyed"), 1.f);
		}
		return;
	}
	Apply(Palette.For(Name));
}

namespace
{
	/** How a hat is set on the head: made wider and taller, drawn down to the brow and tipped back a little. */
	struct FHatFit
	{
		const TCHAR* File;
		float Wide, Tall, Down, Tip;

		FTransform Fit() const
		{
			// About the middle of the brow line; the mesh faces +Y.
			const FVector Brow(0.0, 0.0, 166.0), Scale(Wide, Wide, Tall);
			const float Angle = FMath::DegreesToRadians(Tip);
			const FQuat Back = FQuat::FindBetweenNormals(FVector::UpVector, FVector(0.0, -FMath::Sin(Angle), FMath::Cos(Angle)));
			return FTransform(Back, Brow - Back.RotateVector(Brow * Scale) - FVector(0.0, 0.0, Down), Scale);
		}
	};
	const FHatFit HatFits[] = {
		{ TEXT("aepoint"), 1.22f, 1.65f, 1.6f, 5.f }, { TEXT("aewide"), 1.2f, 1.35f, 1.6f, 4.f }, { TEXT("aecap"), 1.12f, 1.15f, -1.2f, 9.f } };

	const FHatFit* FitOf(const FString& File)
	{
		for (const FHatFit& Each : HatFits)
		{
			if (File == Each.File)
			{
				return &Each;
			}
		}
		return nullptr;
	}
}

bool AshenWear::HatFit(const FString& File, FTransform& Out)
{
	const FHatFit* Hat = FitOf(File);
	Out = Hat ? Hat->Fit() : FTransform::Identity;
	return Hat != nullptr;
}

FTransform AshenWear::Swell(const FString& Which, const FVector& HeadAt)
{
	const FString File = Which.Replace(TEXT("_fine"), TEXT(""));
	const bool bScalp = File.StartsWith(TEXT("k")) && !File.StartsWith(TEXT("kem")) && !File.StartsWith(TEXT("kef")) && (!File.StartsWith(TEXT("kb")) || File == TEXT("kbob") || File == TEXT("kbraid"));
	if (!bScalp)
	{
		return FTransform::Identity;
	}
	const float Size = File == TEXT("kcrop") ? 1.035f : 1.06f;
	const FVector Middle = HeadAt + FVector(0.f, 0.f, 10.f);
	return FTransform(FQuat::Identity, Middle * (1.f - Size), FVector(Size));
}

static void FaceOn(UStaticMeshComponent* Head, const FString& Name, int32 Trait)
{
	// Eyes, freckles and a shadow of beard go with who they are, and stay the same every time.
	const bool bWoman = Name.StartsWith(TEXT("hf"));
	const int32 Who = FCString::Atoi(*Name.Mid(2)) * 7 + Trait * 3 + (bWoman ? 1 : 0);
	static const FLinearColor Irises[] = { FLinearColor(0.10f, 0.045f, 0.016f), FLinearColor(0.05f, 0.14f, 0.24f), FLinearColor(0.09f, 0.13f, 0.045f), FLinearColor(0.17f, 0.085f, 0.022f),
		FLinearColor(0.11f, 0.16f, 0.18f), FLinearColor(0.045f, 0.022f, 0.011f), FLinearColor(0.06f, 0.15f, 0.11f) };
	const FLinearColor Lips[] = { FLinearColor(0.34f, 0.07f, 0.07f, 0.0f), FLinearColor(0.36f, 0.06f, 0.07f, 0.45f), FLinearColor(0.30f, 0.08f, 0.07f, 0.35f), FLinearColor(0.22f, 0.025f, 0.035f, 0.55f) };
	for (int32 Slot = 0; Slot < Head->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Head->GetMaterial(Slot)))
		{
			Paint->SetVectorParameterValue(TEXT("Iris"), Irises[Who % UE_ARRAY_COUNT(Irises)]);
			Paint->SetScalarParameterValue(TEXT("Seed"), Who * 1.37f);
			Paint->SetScalarParameterValue(TEXT("Freckles"), Who % 4 == 1 ? 0.85f : 0.f);
			Paint->SetScalarParameterValue(TEXT("Stubble"), bWoman ? 0.f : 0.25f + 0.2f * (Who % 4));
			Paint->SetVectorParameterValue(TEXT("Paint"), bWoman ? Lips[Who % UE_ARRAY_COUNT(Lips)] : FLinearColor(0.f, 0.f, 0.f, 0.f));
		}
	}
}

void AshenWear::PaintFine(UStaticMeshComponent* Hair, const FString& Name, int32 Trait)
{
	if (Name.StartsWith(TEXT("h")))
	{
		// A head: its skin, its eyes and its lashes each have their own paint.
		for (int32 Slot = 0; Slot < Hair->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInterface* Paint = Hair->GetMaterial(Slot))
			{
				Hair->SetMaterial(Slot, UMaterialInstanceDynamic::Create(Paint, Hair));
			}
		}
		FaceOn(Hair, Name, Trait);
	}
	// Its own paint cuts it into strands.
	else if (UMaterialInterface* Strands = Hair->GetMaterial(0))
	{
		UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Strands, Hair);
		Own->SetScalarParameterValue(TEXT("Strands"), Name.StartsWith(TEXT("kem")) || Name.StartsWith(TEXT("kef")) ? 10.f : 7.f);
		// Brows are finer hairs than those of the head.
		Own->SetScalarParameterValue(TEXT("Thick"), Name.StartsWith(TEXT("kem")) || Name.StartsWith(TEXT("kef")) ? 0.72f : 1.f);
		Hair->SetMaterial(0, Own);
	}
}
