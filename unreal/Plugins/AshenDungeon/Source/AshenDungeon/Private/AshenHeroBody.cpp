#include "AshenHeroBody.h"

#include "AshenUiOptions.h"

#include "AshenCombat.h"
#include "AshenDrape.h"
#include "AshenDyes.h"
#include "AshenModels.h"
#include "AshenSave.h"
#include "AshenWear.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** One of the game's bones and the mannequin bones it copies. Parents come before their children. */
	struct FBoneLink
	{
		const TCHAR* Hero;
		const TCHAR* Parent;
		const TCHAR* Source;
		/** For limbs: the next bone along, on both skeletons, so their different rest poses line up. */
		const TCHAR* HeroNext;
		const TCHAR* SourceNext;
	};

	const FBoneLink Links[] = {
		{ TEXT("torso"), nullptr, TEXT("spine_03"), nullptr, nullptr },
		{ TEXT("head"), TEXT("torso"), TEXT("head"), nullptr, nullptr },
		{ TEXT("uaL"), TEXT("torso"), TEXT("upperarm_l"), TEXT("faL"), TEXT("lowerarm_l") },
		{ TEXT("faL"), TEXT("uaL"), TEXT("lowerarm_l"), TEXT("hdL"), TEXT("hand_l") },
		{ TEXT("hdL"), TEXT("faL"), TEXT("hand_l"), nullptr, nullptr },
		{ TEXT("uaR"), TEXT("torso"), TEXT("upperarm_r"), TEXT("faR"), TEXT("lowerarm_r") },
		{ TEXT("faR"), TEXT("uaR"), TEXT("lowerarm_r"), TEXT("hdR"), TEXT("hand_r") },
		{ TEXT("hdR"), TEXT("faR"), TEXT("hand_r"), nullptr, nullptr },
		{ TEXT("thL"), TEXT("torso"), TEXT("thigh_l"), TEXT("shL"), TEXT("calf_l") },
		{ TEXT("shL"), TEXT("thL"), TEXT("calf_l"), TEXT("ftL"), TEXT("foot_l") },
		{ TEXT("ftL"), TEXT("shL"), TEXT("foot_l"), nullptr, nullptr },
		{ TEXT("thR"), TEXT("torso"), TEXT("thigh_r"), TEXT("shR"), TEXT("calf_r") },
		{ TEXT("shR"), TEXT("thR"), TEXT("calf_r"), TEXT("ftR"), TEXT("foot_r") },
		{ TEXT("ftR"), TEXT("shR"), TEXT("foot_r"), nullptr, nullptr },
	};

	/** The worn file for a chest piece, going by the words in its name. */
	void Chest(const FAshenItem& Item, TArray<FString>& Out)
	{
		const FString& Name = Item.Base;
		auto Has = [&Name](const TCHAR* Word) { return Name.Contains(Word); };
		if (Item.Class == TEXT("Warrior") && (Has(TEXT("Battle Tunic")) || Has(TEXT("Furhide")) || Name == TEXT("Plate")))
		{
			Out.Add(Has(TEXT("Tunic")) ? TEXT("awgambm") : Has(TEXT("Furhide")) ? TEXT("awhidem") : TEXT("awplatem"));
		}
		else if (Item.Class == TEXT("Mage") && Has(TEXT("Mage Coat")))
		{
			Out.Append({ TEXT("amwarm"), TEXT("acslv") });
		}
		else if (Item.Class == TEXT("Mage") && Has(TEXT("Archmage")))
		{
			Out.Append({ TEXT("amarchm"), TEXT("amarchslv") });
		}
		else if (Item.Class == TEXT("Mage") && Name == TEXT("Robe"))
		{
			Out.Append({ TEXT("amrobem"), TEXT("arslv") });
		}
		else if (Has(TEXT("Plate")) || Has(TEXT("Grey Warden")) || Has(TEXT("Crimson Oath")))
		{
			Out.Add(TEXT("aplatem"));
		}
		else if (Has(TEXT("Surcoat")) || Has(TEXT("Tabard")))
		{
			Out.Append({ TEXT("amailm"), TEXT("atabm") });
		}
		else if (Has(TEXT("Mail")) || Has(TEXT("Brigandine")))
		{
			Out.Add(TEXT("amailm"));
		}
		else if (Has(TEXT("Robe")) || Has(TEXT("Vestments")) || Has(TEXT("Shroud")) || Has(TEXT("Mantle")) || Has(TEXT("Hides")))
		{
			Out.Append({ TEXT("arobem"), TEXT("arslv") });
		}
		else if (Has(TEXT("Coat")))
		{
			Out.Append({ TEXT("acoatm"), TEXT("acslv") });
		}
		else
		{
			Out.Add(TEXT("aleathm"));
		}
	}

	/** The worn file for a piece in one of the smaller slots; empty when none is made. */
	const TCHAR* Piece(const FString& Name)
	{
		// Longer words first, so that "Spiked Mantle" is not taken for a plain one.
		struct FPiece { const TCHAR* Word; const TCHAR* File; };
		static const FPiece Pieces[] = {
			{ TEXT("Spiked Mantle"), TEXT("assmantle") }, { TEXT("Mantle"), TEXT("asmantle") }, { TEXT("Shawl"), TEXT("asshawl") },
			{ TEXT("Pauldrons"), TEXT("aspauld") }, { TEXT("Spaulders"), TEXT("asspaul") }, { TEXT("Epaulets"), TEXT("asepau") },
			{ TEXT("Shoulderguards"), TEXT("assguard") }, { TEXT("Leaf Pads"), TEXT("asleaf") },
			{ TEXT("Gauntlets"), TEXT("ahgaunt") }, { TEXT("Gloves"), TEXT("ahglove") }, { TEXT("Bracers"), TEXT("ahbracer") }, { TEXT("Wraps"), TEXT("ahwrap") },
			{ TEXT("Leggings"), TEXT("allegging") }, { TEXT("Skirt"), TEXT("alskirt") }, { TEXT("Breeches"), TEXT("albreech") },
			{ TEXT("Greaves"), TEXT("algreave") }, { TEXT("Legplates"), TEXT("allegplate") },
			{ TEXT("Sabatons"), TEXT("afsabaton") }, { TEXT("Boots"), TEXT("afboot") }, { TEXT("Treads"), TEXT("aftread") },
			{ TEXT("Sandals"), TEXT("afsandal") }, { TEXT("Slippers"), TEXT("afslipper") },
			{ TEXT("Masked Hood"), TEXT("aemask") }, { TEXT("Antlered Hood"), TEXT("aepstag") }, { TEXT("Hood"), TEXT("aehood") },
			{ TEXT("Cowl"), TEXT("aecowl") }, { TEXT("Plague Mask"), TEXT("aeplague") }, { TEXT("Cap"), TEXT("aecap") },
			{ TEXT("Wizard Hat"), TEXT("aepoint") }, { TEXT("Wide Hat"), TEXT("aewide") },
			{ TEXT("Bone Crown"), TEXT("aebone") }, { TEXT("Bone Circlet"), TEXT("aebone") }, { TEXT("Circlet"), TEXT("aecirc") }, { TEXT("Laurel"), TEXT("aelaurel") },
			{ TEXT("Stag Pelt"), TEXT("aepstag") }, { TEXT("Wolf Pelt"), TEXT("aepwolf") }, { TEXT("Bear Pelt"), TEXT("aepbear") },
			{ TEXT("Greathelm"), TEXT("aegreat") }, { TEXT("Sallet"), TEXT("aesallet") }, { TEXT("Barbute"), TEXT("aesallet") }, { TEXT("Helm"), TEXT("aeopen") } };
		for (const FPiece& Each : Pieces)
		{
			if (Name.Contains(Each.Word))
			{
				return Each.File;
			}
		}
		return nullptr;
	}

	using AshenWear::FindPart;



	void ReadRest(const USkeletalMesh& Mesh, TMap<FName, FTransform>& Out)
	{
		const FReferenceSkeleton& Skeleton = Mesh.GetRefSkeleton();
		TArray<FTransform> Space;
		for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
		{
			const int32 Parent = Skeleton.GetParentIndex(Bone);
			const FTransform Local = Skeleton.GetRefBonePose()[Bone];
			Space.Add(Parent == INDEX_NONE ? Local : Local * Space[Parent]);
			Out.Add(Skeleton.GetBoneName(Bone), Space[Bone]);
		}
	}
}

UAshenHeroBody::UAshenHeroBody()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool UAshenHeroBody::Build()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mannequin = Hero ? Hero->GetMesh() : nullptr;
	USkeletalMesh* Body = FindPart(TEXT("hbm"));
	if (!Mannequin || !Mannequin->GetSkeletalMeshAsset() || !Body)
	{
		return false;
	}
	ReadRest(*Body, HeroRest);
	ReadRest(*Mannequin->GetSkeletalMeshAsset(), MannequinRest);

	Dress(TArray<FAshenItem>());

	// A soft white light that goes where the hero goes, so that what is worn can be seen.
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(Hero);
	Lamp->SetupAttachment(Hero->GetRootComponent());
	Lamp->IntensityUnits = ELightUnits::Candelas;
	Lamp->Intensity = 9.f;
	Lamp->AttenuationRadius = 650.f;
	Lamp->LightColor = FColor(225, 232, 255);
	Lamp->CastShadows = false;
	Lamp->RegisterComponent();
	Lamp->SetRelativeLocation(FVector(-60.f, 40.f, 170.f));

	for (int32 Side = 0; Side < 2; ++Side)
	{
		UStaticMeshComponent* Hand = NewObject<UStaticMeshComponent>(Hero);
		Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hand->SetCanEverAffectNavigation(false);
		Hand->SetupAttachment(Mannequin);
		Hand->RegisterComponent();
		Hands.Add(Hand);
		// A glove goes wherever its hand goes.
		UStaticMeshComponent* Glove = NewObject<UStaticMeshComponent>(Hero);
		Glove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Glove->SetCanEverAffectNavigation(false);
		Glove->SetupAttachment(Hand);
		Glove->RegisterComponent();
		Gloves.Add(Glove);
	}

	// Unseen, the mannequin still has to animate.
	Mannequin->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Mannequin->SetVisibility(false, false);
	AddTickPrerequisiteComponent(Mannequin);
	return true;
}

void UAshenHeroBody::Dress(const TArray<FAshenItem>& Worn, FName HeroClass, const FAshenPerson* Person)
{
	const FAshenItem* Slots[6] = {};
	const TCHAR* Kinds[6] = { TEXT("Armor"), TEXT("Helm"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet") };
	for (const FAshenItem& Item : Worn)
	{
		for (int32 Index = 0; Index < 6; ++Index)
		{
			if (Item.Slot == Kinds[Index])
			{
				Slots[Index] = &Item;
			}
		}
	}

	const bool bShaped = Person && Person->Shaped;
	Trait = bShaped ? Person->HairColour + Person->Skin : 0;
	const int32 Face = bShaped ? FMath::Clamp(Person->Face, 0, 5) + 1 : 1;
	TArray<FString> Names = { TEXT("hbm"), FString::Printf(TEXT("hm%d"), Face), TEXT("hcm") };
	// Plain clothes where nothing is worn.
	if (Slots[0])
	{
		Chest(*Slots[0], Names);
	}
	// Only the linen, while they are being shaped.
	else if (HeroClass == TEXT("Plain"))
	{
	}
	// Necromancers and Shamans start in robes.
	else if (HeroClass == TEXT("Necromancer") || HeroClass == TEXT("Shaman"))
	{
		Names.Append({ TEXT("arobem"), TEXT("arslv") });
	}
	else
	{
		Names.Add(TEXT("aleathm"));
	}
	const TCHAR* Legs = Slots[4] ? Piece(Slots[4]->Base) : TEXT("allegging");
	const TCHAR* Feet = Slots[5] ? Piece(Slots[5]->Base) : TEXT("afboot");
	for (const TCHAR* File : { Legs, Feet, Slots[2] ? Piece(Slots[2]->Base) : nullptr, Slots[3] ? Piece(Slots[3]->Base) : nullptr })
	{
		if (File)
		{
			Names.Add(File);
		}
	}
	bool bCovered = false, bUnderHat = false;
	if (Slots[1])
	{
		const FString& Helm = Slots[1]->Base;
		if (const TCHAR* File = Piece(Helm))
		{
			Names.Add(File);
			bCovered = !Helm.Contains(TEXT("Circlet")) && !Helm.Contains(TEXT("Laurel")) && !Helm.Contains(TEXT("Crown"));
			const FString Hat(File);
			bUnderHat = Hat == TEXT("aepoint") || Hat == TEXT("aewide") || Hat == TEXT("aecap") || Hat == TEXT("aeopen");
		}
		for (const TCHAR* Extra : { Helm.Contains(TEXT("Horned")) ? TEXT("aehorns") : nullptr, Helm.Contains(TEXT("Winged")) ? TEXT("aewings") : nullptr,
			Helm.Contains(TEXT("Plumed")) ? TEXT("aecrest") : nullptr })
		{
			if (Extra)
			{
				Names.Add(Extra);
			}
		}
	}
	// Long hair hangs out below a hat; short hair is cropped to sit inside it. Hoods and closed helms hide it.
	static const TCHAR* Styles[] = { TEXT("kshort"), TEXT("kcrop"), TEXT("kswept"), TEXT("khawk"), TEXT("kcurls"), TEXT("kbob"), TEXT("klong"), TEXT("kpony"),
		TEXT("kbraid"), TEXT("kknot"), TEXT(""), TEXT("kfringe") };
	const FString Hair = bShaped ? FString(Styles[FMath::Clamp(Person->Hair, 0, UE_ARRAY_COUNT(Styles) - 1)]) : FString(FAshenPalette::HairOf(HeroClass));
	const bool bShort = Hair == TEXT("kshort") || Hair == TEXT("kcurls") || Hair == TEXT("khawk") || Hair == TEXT("kswept") || Hair == TEXT("kknot");
	if ((!bCovered || bUnderHat) && !Hair.IsEmpty())
	{
		Names.Add(bUnderHat && bShort ? FString(TEXT("kcrop")) : Hair);
		// A close crop lies beneath every style, so no scalp shows where the locks part.
		if (!bUnderHat && Hair != TEXT("kcrop"))
		{
			Names.Add(TEXT("kcrop"));
		}
	}
	bFullHair = !bUnderHat;
	Names.Add(FString::Printf(TEXT("kem%d"), Face));
	static const TCHAR* Beards[] = { TEXT(""), TEXT("kbshort"), TEXT("kbfull"), TEXT("kbbraid"), TEXT("kbgoat"), TEXT("kbmust") };
	const bool bWoman = bShaped && Person->Female;
	if (bShaped && !bWoman && Person->Beard > 0 && (!bCovered || bUnderHat))
	{
		Names.Add(FString::Printf(TEXT("%s%d"), Beards[FMath::Clamp(Person->Beard, 0, UE_ARRAY_COUNT(Beards) - 1)], Face));
	}
	for (FString& Name : Names)
	{
		// The Mage coat has a repaired copy; the body is drawn in a little under whatever is worn.
		if (Name == TEXT("amwarm") && FindPart(TEXT("amwarm_mage")))
		{
			Name = TEXT("amwarm_mage");
		}
		else if (Name == TEXT("hbm") && FindPart(TEXT("hbm_under")))
		{
			Name = TEXT("hbm_under");
		}
		if (bWoman)
		{
			Name = AshenWear::Womans(Name);
		}
	}
	PutOn(AshenWear::Masked(Names));

	const FAshenItem* Back = Worn.FindByPredicate([](const FAshenItem& Item) { return Item.Slot == TEXT("Cape"); });
	// The model hangs 195 cm below its top: a short cape is drawn up to the waist, the others to the shins.
	CapeLength = !Back ? 0.f : Back->Base.Contains(TEXT("Short")) ? 0.38f : 0.57f;
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Back && !Cape && Hero && Hero->GetMesh())
	{
		Cape = NewObject<UAshenCape>(Hero);
		Cape->SetupAttachment(Hero->GetMesh());
		Cape->RegisterComponent();
	}
	if (Cape)
	{
		Cape->SetVisibility(Back != nullptr);
		if (Back)
		{
			Cape->Cut(195.f * CapeLength);
		}
	}
	if (!Straps && Hero && Hero->GetMesh())
	{
		Straps = NewObject<UAshenStrap>(Hero);
		Straps->SetupAttachment(Hero->GetMesh());
		Straps->RegisterComponent();
	}
	StrapsFor.Reset();
	FAshenPalette Palette(HeroClass, Worn);
	if (Person)
	{
		Palette.Of(*Person);
		Breadth = bShaped ? FMath::Clamp(Person->Build, 0, 2) * 0.085f + 0.92f : 1.f;
	}
	GloveKind.Reset();
	if (const FAshenItem* On = Slots[3])
	{
		const FName Of = On->Class.IsNone() ? HeroClass : On->Class;
		const FString& Base = On->Base;
		GloveKind = Base.Contains(TEXT("Gauntlet")) ? TEXT("plate") : Base.Contains(TEXT("Wrap")) ? TEXT("wrap") : Base.Contains(TEXT("Bracer")) ? TEXT("bracer")
			: Of == TEXT("Mage") || Of == TEXT("Necromancer") ? TEXT("cloth") : Of == TEXT("Warrior") || Of == TEXT("Paladin") ? TEXT("mail") : TEXT("leather");
	}
	if (!GloveKind.IsEmpty())
	{
		if (!GlovePaint)
		{
			UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_Glove.M_Glove"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			GlovePaint = Paint ? UMaterialInstanceDynamic::Create(Paint, this) : nullptr;
		}
		if (GlovePaint)
		{
			GlovePaint->SetVectorParameterValue(TEXT("Cloth"), Palette.Hands.Cloth);
			GlovePaint->SetVectorParameterValue(TEXT("Leather"), Palette.Hands.Leather);
			GlovePaint->SetVectorParameterValue(TEXT("MetalC"), Palette.Hands.Metal);
			GlovePaint->SetVectorParameterValue(TEXT("Trim"), Palette.Hands.Trim);
		}
	}
	Dye(Palette);
	if (ACharacter* Built = Cast<ACharacter>(GetOwner()))
	{
		// The left-handed are the same fighters, seen the other way round.
		Built->GetMesh()->SetRelativeScale3D(FVector(AshenUi::Choices().bLeftHanded ? -Breadth : Breadth, Breadth, 1.f));
	}
}

void UAshenHeroBody::Dye(const FAshenPalette& Palette)
{
	for (UStaticMeshComponent* Hair : LooseHair)
	{
		AshenWear::Colour(Hair, Hair->GetStaticMesh()->GetName(), Outfit, Palette);
	}
	for (UPoseableMeshComponent* Part : Parts)
	{
		if (Part && Part->GetSkinnedAsset())
		{
			AshenWear::Colour(Part, Part->GetSkinnedAsset()->GetName(), Outfit, Palette);
		}
	}
	for (UStaticMeshComponent* Hand : Hands)
	{
		if (Hand)
		{
			if (!Cast<UMaterialInstanceDynamic>(Hand->GetMaterial(0)))
			{
				if (UMaterialInterface* Painted = Hand->GetMaterial(0))
				{
					UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Painted, Hand);
					Own->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColorFactor")), HandSkin);
					Hand->SetMaterial(0, Own);
				}
			}
			if (UMaterialInstanceDynamic* Look = Cast<UMaterialInstanceDynamic>(Hand->GetMaterial(0)))
			{
				Look->SetVectorParameterValue(TEXT("BaseColorFactor"), HandSkin * Palette.Skin);
				Look->SetVectorParameterValue(TEXT("Skin"), Palette.Skin);
			}
		}
	}
	if (Cape)
	{
		Cape->Dye(Palette.Cape.Cloth, Palette.Cape.Trim);
	}
}

void UAshenHeroBody::Sheathed(FName Place, float Length)
{
	Scabbards.Add(Place, Length);
}

void UAshenHeroBody::Buckle()
{
	if (!Straps)
	{
		return;
	}
	// Cut anew only when what is worn or carried has changed.
	const auto Rides = [this](const TCHAR* Place) { const TObjectPtr<USceneComponent>* At = Carries.Find(Place); return At && *At && (*At)->GetNumChildrenComponents() > 0; };
	const bool bBaldric = Rides(TEXT("Blade")) || Rides(TEXT("Back")) || Rides(TEXT("Shield")) || Rides(TEXT("Quiver")), bCaped = CapeLength > 0.f;
	const bool bBelt = Rides(TEXT("Hip")) || Rides(TEXT("HipBack")) || Rides(TEXT("Loop")) || Rides(TEXT("Front"));
	TArray<UAshenStrap::FHung> Hung;
	FString Now = FString::Printf(TEXT("%d%d%d "), bBelt, bBaldric, bCaped) + FString::Join(Outfit, TEXT(" "));
	for (const TCHAR* Place : { TEXT("Hip"), TEXT("HipBack") })
	{
		if (const float* Length = Scabbards.Find(Place))
		{
			const FTransform At = CarryRest(Place);
			Hung.Add({ At.GetLocation(), At.GetRotation().GetAxisZ(), *Length, FCString::Strcmp(Place, TEXT("Hip")) == 0 });
			Now += FString::Printf(TEXT(" %s%.0f"), Place, *Length);
		}
	}
	Now += BeltHide.ToString() + BeltMetal.ToString();
	if (Now != StrapsFor)
	{
		StrapsFor = Now;
		Straps->Dye(BeltHide, BeltMetal);
		Straps->Cut(Outfit, Hung, bBelt, bBaldric, bCaped);
	}
}

void UAshenHeroBody::PlaceCape(const TMap<FName, FTransform>& Pose, const TMap<FName, FQuat>& Turns, float DeltaTime)
{
	const FTransform* Torso = Pose.Find(TEXT("torso"));
	const FTransform* Rest = HeroRest.Find(TEXT("torso"));
	const FQuat* Turn = Turns.Find(TEXT("torso"));
	if (!Cape || CapeLength <= 0.f || !Torso || !Rest || !Turn)
	{
		return;
	}
	// Whatever stood by the resting body goes with it.
	CapeLie = FTransform(*Turn, Torso->GetLocation() - Turn->RotateVector(Rest->GetLocation()));
	TArray<FAshenRod> Rods;
	const auto Rod = [&](const FVector& A, const FVector& B, float Thick) { Rods.Add({ CapeLie.TransformPosition(A), CapeLie.TransformPosition(B), Thick }); };
	// As thick as what is worn is: how far that stands out behind, at the hips and between the shoulders.
	float Hip[24], Across[24];
	UAshenStrap::Girth(Outfit, Hip, Across);
	const float Waist = FMath::Max3(Hip[17], Hip[18], Hip[19]) + 2.5f, Back = FMath::Max3(Across[17], Across[18], Across[19]) + 2.f;
	// The back, broad at the shoulders and again at the hips.
	Rod(FVector(-8.0, 0.0, 104.0), FVector(-9.0, 0.0, 128.0), FMath::Max(Waist, Back * 0.92f));
	Rod(FVector(8.0, 0.0, 104.0), FVector(9.0, 0.0, 128.0), FMath::Max(Waist, Back * 0.92f));
	Rod(FVector(-13.0, 0.0, 135.0), FVector(13.0, 0.0, 135.0), Back);
	Rod(FVector(-9.0, 0.0, 90.0), FVector(9.0, 0.0, 90.0), Waist + 1.f);
	struct FLimb { const TCHAR* From; const TCHAR* To; float Thick; };
	for (const FLimb& Limb : { FLimb{ TEXT("thL"), TEXT("shL"), 11.5f }, FLimb{ TEXT("shL"), TEXT("ftL"), 9.f }, FLimb{ TEXT("thR"), TEXT("shR"), 11.5f }, FLimb{ TEXT("shR"), TEXT("ftR"), 9.f }, FLimb{ TEXT("uaL"), TEXT("faL"), 7.f }, FLimb{ TEXT("uaR"), TEXT("faR"), 7.f } })
	{
		const FTransform* From = Pose.Find(Limb.From);
		const FTransform* To = Pose.Find(Limb.To);
		if (From && To)
		{
			Rods.Add({ From->GetLocation(), To->GetLocation(), Limb.Thick });
		}
	}
	// Loaded, the cloth is pressed flat between the shoulders and what is slung there.
	Cape->Fall(CapeLie, Rods, Laden() ? BackOut() + 2.2f : 0.f, DeltaTime);
}

bool UAshenHeroBody::Laden() const
{
	for (const TPair<FName, TObjectPtr<USceneComponent>>& Each : Carries)
	{
		if (Each.Value && Each.Value->GetNumChildrenComponents() > 0 && (Each.Key == TEXT("Blade") || Each.Key == TEXT("Back") || Each.Key == TEXT("Shield") || Each.Key == TEXT("Quiver")))
		{
			return true;
		}
	}
	return false;
}

void UAshenHeroBody::PutOn(const TArray<FString>& Names)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mannequin = Hero ? Hero->GetMesh() : nullptr;
	if (!Mannequin || Names == Outfit)
	{
		return;
	}
	Outfit = Names;
	for (UPoseableMeshComponent* Part : Parts)
	{
		Part->DestroyComponent();
	}
	Parts.Reset();
	for (UStaticMeshComponent* Hair : LooseHair)
	{
		Hair->DestroyComponent();
	}
	LooseHair.Reset();
	for (const FString& Name : Names)
	{
		// A closed helm is cut to the old head, which it hides whole.
		const bool bHidden = Name.StartsWith(TEXT("h")) && (Names.Contains(TEXT("aegreat")) || Names.Contains(TEXT("aeplague")));
		UStaticMesh* Hat = AshenWear::FindHat(Name);
		UStaticMesh* Fine = Hat ? Hat : bHidden ? nullptr : AshenWear::FindFine(Name);
		USkeletalMesh* Mesh = Fine ? nullptr : FindPart(Name);
		if (UStaticMesh* Loose = Fine ? Fine : Mesh ? nullptr : AshenWear::FindLoose(Name))
		{
			UStaticMeshComponent* Hair = NewObject<UStaticMeshComponent>(Hero);
			Hair->SetStaticMesh(Loose);
			Hair->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Hair->SetCanEverAffectNavigation(false);
			Hair->SetupAttachment(Mannequin);
			Hair->RegisterComponent();
			if (Hat)
			{
				AshenWear::PaintHat(Hair);
			}
			else if (Fine)
			{
				AshenWear::PaintFine(Hair, Name, Trait);
			}
			else
			{
				AshenWear::Cover(Hair, Name, Names);
			}
			LooseHair.Add(Hair);
			continue;
		}
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("Ashen: hero part %s is not imported"), *Name);
			continue;
		}
		UPoseableMeshComponent* Part = NewObject<UPoseableMeshComponent>(Hero);
		Part->SetSkinnedAssetAndUpdate(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(Mannequin);
		Part->RegisterComponent();
		Parts.Add(Part);

		// What another piece covers is not drawn, so nothing pokes through what is worn over it.
		AshenWear::Cover(Part, Name, Outfit);
	}
}


USceneComponent* UAshenHeroBody::Grip(FName Socket)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Parts.IsEmpty() || !Hero)
	{
		return nullptr;
	}
	if (const TObjectPtr<USceneComponent>* Found = Grips.Find(Socket))
	{
		return *Found;
	}
	USceneComponent* Anchor = NewObject<USceneComponent>(Hero);
	Anchor->SetupAttachment(Hero->GetMesh());
	Anchor->RegisterComponent();
	Grips.Add(Socket, Anchor);
	return Anchor;
}

USceneComponent* UAshenHeroBody::Carry(FName Place)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Parts.IsEmpty() || !Hero)
	{
		return nullptr;
	}
	if (const TObjectPtr<USceneComponent>* Found = Carries.Find(Place))
	{
		return *Found;
	}
	USceneComponent* Anchor = NewObject<USceneComponent>(Hero);
	Anchor->SetupAttachment(Hero->GetMesh());
	Anchor->RegisterComponent();
	Anchor->SetRelativeTransform(CarryRest(Place));
	Carries.Add(Place, Anchor);
	return Anchor;
}

float UAshenHeroBody::BackOut() const
{
	float Hip[24], Across[24];
	UAshenStrap::Girth(Outfit, Hip, Across);
	return FMath::Max3(Across[17], Across[18], Across[19]);
}

FTransform UAshenHeroBody::CarryRest(FName Place) const
{
	// The file's body faces +Y with its left at +X. A weapon runs along the anchor's Z, edge to its X.
	const bool bSkirts = Outfit.ContainsByPredicate([](const FString& Part) { return Part.Contains(TEXT("robe")) || Part.Contains(TEXT("coat")) || Part.Contains(TEXT("arch")) || Part.Contains(TEXT("warm")); });
	const bool bPlate = Outfit.ContainsByPredicate([](const FString& Part) { return Part.Contains(TEXT("plate")) || Part.Contains(TEXT("mail")); });
	const float Bulk = bSkirts ? 7.f : bPlate ? 4.f : 0.f;
	// Where the back ends: over the plate or the coat, and over the cape if there is one. Things are laid on it by their own depth.
	const float Out = BackOut() + (CapeLength > 0.f ? 3.f : 0.4f);
	FVector At, Along, Edge;
	// Close against whatever is worn there: how far it stands out from the middle, over the arc the scabbard lies along.
	float Hip[24], Across[24];
	UAshenStrap::Girth(Outfit, Hip, Across);
	const auto Side = [&Hip](int32 Middle)
	{
		float Most = 0.f;
		for (int32 Index = Middle - 4; Index <= Middle; ++Index)
		{
			const int32 At_ = (Index + 24) % 24;
			Most = FMath::Max(Most, Hip[At_] * FMath::Abs(FMath::Cos(FMath::DegreesToRadians(At_ * 15.f))));
		}
		return Most;
	};
	if (Place == TEXT("Hip"))
	{
		// Hilt forward and up, the point trailing behind the leg.
		At = FVector(Side(3) + 2.4f, 8.f, 93.f);
		Along = FVector(0.06, -0.55, -0.83);
		Edge = FVector(0.0, 0.83, -0.55);
	}
	else if (Place == TEXT("HipBack"))
	{
		At = FVector(-Side(14) - 2.2f, -5.f, 96.f);
		Along = FVector(-0.1, -0.34, -0.93);
		Edge = FVector(0.0, 0.93, -0.34);
	}
	else if (Place == TEXT("Loop"))
	{
		// Through a ring on the belt, head uppermost.
		At = FVector(-21.f - Bulk, -7.f, 80.f);
		Along = FVector(-0.04, -0.1, 0.99);
		Edge = FVector(0.0, 1.0, 0.1);
	}
	else if (Place == TEXT("Front"))
	{
		At = FVector(14.f + Bulk * 0.5f, 14.f + Bulk * 0.5f, 100.f);
		Along = FVector(0.12, 0.12, -0.98);
		Edge = FVector(1.0, 0.0, 0.12);
	}
	else if (Place == TEXT("Shield"))
	{
		At = FVector(0.f, -Out, 124.f);
		Along = FVector(0.0, 0.0, 1.0);
		Edge = FVector(-1.0, 0.0, 0.0);
	}
	else if (Place == TEXT("Quiver"))
	{
		At = FVector(-3.f, -Out - 5.5f, 121.f);
		Along = FVector(-0.4, 0.07, 0.91);
		Edge = FVector(0.91, 0.0, 0.4);
	}
	else if (Place == TEXT("Blade"))
	{
		// A long blade: the hilt over the right shoulder, the point at the left hip.
		At = FVector(-19.f, -Out - 2.2f, 150.f);
		Along = FVector(0.5, 0.03, -0.86);
		Edge = FVector(0.86, 0.0, 0.5);
	}
	else
	{
		// A haft or a bow: slung across, its head over the right shoulder.
		At = FVector(-2.f, -Out, 118.f);
		Along = FVector(-0.45, -0.05, 0.89);
		Edge = FVector(0.89, 0.0, 0.45);
	}
	return FTransform(FRotationMatrix::MakeFromZX(Along.GetSafeNormal(), Edge.GetSafeNormal()).ToQuat(), At);
}

void UAshenHeroBody::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mannequin = Hero ? Hero->GetMesh() : nullptr;
	if (!Mannequin || Parts.IsEmpty())
	{
		return;
	}
	auto Now = [Mannequin](const TCHAR* Bone) { return Mannequin->GetSocketTransform(Bone, RTS_Component); };

	// The template lets the mannequin go half limp when hit, which warps this body. Only the dead go limp.
	const bool bAlive = AshenCombat::IsAlive(Hero);
	USkeletalMeshComponent* Limp = Hero->GetMesh();
	if (bAlive && Limp->IsAnySimulatingPhysics())
	{
		Limp->SetAllBodiesSimulatePhysics(false);
		Limp->SetPhysicsBlendWeight(0.f);
	}

	// Instead: a short flinch at each hit, and below a third of health a stoop with heavy breathing.
	const double HP = AshenCombat::GetNumber(Hero, TEXT("Current HP"), 1.0);
	const double MaxHP = FMath::Max(AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0), 1.0);
	// How much of a start it gives depends on how much it took.
	Flinch = HP < LastHP ? FMath::Max(Flinch, FMath::Clamp(static_cast<float>((LastHP - HP) / MaxHP) * 5.f, 0.15f, 1.f)) : FMath::Max(0.f, Flinch - DeltaTime * 5.f);
	// A heavy knock throws the body back over its feet, and it swings upright again as a sprung thing does.
	{
		const float Tick = FMath::Min(DeltaTime, 0.033f);
		ReelSpeed += (Reel * -95.0 - ReelSpeed * 13.0) * Tick;
		Reel += ReelSpeed * Tick;
	}
	LastHP = HP;
	Wounded = FMath::FInterpTo(Wounded, bAlive && HP < MaxHP * 0.35 ? 1.f : 0.f, DeltaTime, 4.f);
	Breath += DeltaTime * 3.2f;
	// Degrees forward from upright; the mesh faces +Y.
	const float Stoop = Wounded * (10.f + 3.f * FMath::Sin(Breath)) - (bAlive ? 7.f * Flinch : 0.f);
	auto Tip = [](float Degrees)
	{
		const float Angle = FMath::DegreesToRadians(Degrees);
		return FQuat::FindBetweenNormals(FVector::UpVector, FVector(0.f, FMath::Sin(Angle), FMath::Cos(Angle)));
	};

	// Below a quarter of health, walking turns into a limp on the right leg: the knee stays stiff,
	// and the body drops and leans each time the weight lands on it.
	const float Moving = FMath::Clamp(Hero->GetVelocity().Size2D() / 80.f, 0.f, 1.f);
	Limping = FMath::FInterpTo(Limping, bAlive && HP < MaxHP * 0.25 ? Moving : 0.f, DeltaTime, 5.f);
	const float Planted = FMath::Clamp((Now(TEXT("foot_l")).GetLocation().Z - Now(TEXT("foot_r")).GetLocation().Z) / 10.f + 0.2f, 0.f, 1.f);
	OnBadLeg = FMath::FInterpTo(OnBadLeg, FMath::SmoothStep(0.f, 1.f, Planted) * Limping, DeltaTime, 9.f);
	const float Sway = FMath::DegreesToRadians(5.5f * OnBadLeg);
	// The hero's right is -X.
	const FQuat Roll = FQuat::FindBetweenNormals(FVector::UpVector, FVector(-FMath::Sin(Sway), 0.f, FMath::Cos(Sway)));

	MindVault(Cast<ACharacter>(GetOwner()));
	Driven = FMath::Lerp(Driven, bAlive ? Wanted.Drive : 0.f, 1.f - FMath::Exp(-18.f * DeltaTime));
	TMap<FName, FTransform> Pose;
	TMap<FName, FQuat> Turns;
	for (const FBoneLink& Link : Links)
	{
		const FTransform* Rest = HeroRest.Find(Link.Hero);
		const FTransform* SourceRest = MannequinRest.Find(Link.Source);
		if (!Rest || !SourceRest)
		{
			continue;
		}
		FQuat Turn = Now(Link.Source).GetRotation() * SourceRest->GetRotation().Inverse();
		if (Link.HeroNext && HeroRest.Contains(Link.HeroNext) && MannequinRest.Contains(Link.SourceNext))
		{
			const FVector Mine = HeroRest[Link.HeroNext].GetLocation() - Rest->GetLocation();
			const FVector Theirs = MannequinRest[Link.SourceNext].GetLocation() - SourceRest->GetLocation();
			Turn = Turn * FQuat::FindBetweenVectors(Mine, Theirs);
		}
		else if (Link.Parent && FCString::Strncmp(Link.Hero, TEXT("hd"), 2) == 0)
		{
			// A hand keeps in line with its forearm.
			const FName Arm(Link.Parent);
			const bool bLeft = FString(Link.Hero).EndsWith(TEXT("L"));
			const FQuat ArmDelta = Now(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r")).GetRotation()
				* MannequinRest[bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r")].GetRotation().Inverse();
			if (const FQuat* ArmTurn = Turns.Find(Arm))
			{
				Turn = Turn * (ArmDelta.Inverse() * *ArmTurn);
			}
		}

		if (Vault != EVault::None)
		{
			// Its own movement, from the body as it stands: knees to the chest, or legs flung wide.
			const FString Of(Link.Hero);
			const bool bLeft = Of.EndsWith(TEXT("L"));
			auto Bend = [](double Forward, double Outward) { return FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Outward)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Forward)); };
			const double T = VaultTuck, S = VaultSplit, Side = bLeft ? 1.0 : -1.0;
			Turn = Of.StartsWith(TEXT("th")) ? Bend(112.0 * T + (bLeft ? 38.0 : -30.0) * S, -Side * (6.0 + 22.0 * S)) : Of.StartsWith(TEXT("sh")) ? Bend(-22.0 * T + (bLeft ? 30.0 : -38.0) * S, -Side * (6.0 + 22.0 * S))
				: Of.StartsWith(TEXT("ft")) ? Bend(-10.0 * T - 24.0 * S, 0.0) : Of.StartsWith(TEXT("ua")) ? Bend(52.0 * T + 20.0 * S, -Side * (14.0 + 62.0 * S)) : Of.StartsWith(TEXT("fa")) || Of.StartsWith(TEXT("hd")) ? Bend(100.0 * T + 34.0 * S, -Side * (6.0 + 52.0 * S))
				: Of == TEXT("head") ? Bend(-52.0 * T, 0.0) : Bend(-34.0 * T, 0.0);
		}
		else if (!Link.Parent)
		{
			// The hips give a little; the back gives more, further down.
			const FVector Fallen(Reel.X * 0.45, Reel.Y * 0.45, 1.0);
			Turn = FQuat::FindBetweenVectors(FVector::UpVector, Fallen) * Roll * Tip(Stoop + 9.f * Driven) * Turn;
		}
		else if (FCString::Strcmp(Link.Hero, TEXT("head")) == 0)
		{
			// The head drops a little further.
			Turn = Tip(Stoop * 0.6f) * Turn;
		}

		const FName Bone(Link.Hero);
		if (Bone == TEXT("thR"))
		{
			// A shorter swing of the hurt leg.
			Turn = FQuat::Slerp(Turn, FQuat::Identity, 0.35f * Limping);
		}
		else if (Bone == TEXT("shR") && Turns.Contains(TEXT("thR")))
		{
			Turn = FQuat::Slerp(Turn, Turns[TEXT("thR")], 0.7f * Limping);
		}

		FVector Location;
		if (Link.Parent)
		{
			const FName Parent(Link.Parent);
			if (!Pose.Contains(Parent))
			{
				continue;
			}
			Location = Pose[Parent].GetLocation() + Turns[Parent].RotateVector(Rest->GetLocation() - HeroRest[Parent].GetLocation());
		}
		else
		{
			// The hips carry the whole body, scaled to the shorter legs.
			const FTransform* Hips = MannequinRest.Find(TEXT("pelvis"));
			const float Scale = Hips ? Rest->GetLocation().Z / Hips->GetLocation().Z : 1.f;
			Location = Rest->GetLocation() + (Hips && Vault == EVault::None ? (Now(TEXT("pelvis")).GetLocation() - Hips->GetLocation()) * Scale : FVector::ZeroVector);
			// The hips go with a blow, forward and a little down.
			Location += FVector(0.f, 15.f * Driven, -4.5f * FMath::Abs(Driven));
			Location.Z -= 3.2f * OnBadLeg + 5.f * FMath::Min(Reel.Size(), 1.0);
		}
		Turns.Add(Link.Hero, Turn);
		Pose.Add(Link.Hero, FTransform(Turn * Rest->GetRotation(), Location, Rest->GetScale3D()));
	}

	if (Vault == EVault::None)
	{
		PlantFeet(Pose, Turns);
	}
	PlaceArms(Pose, Turns, DeltaTime);
	Tumble(Pose, Turns);

	const FTransform* HeadRest = HeroRest.Find(TEXT("head"));
	const FTransform* HeadNow = Pose.Find(TEXT("head"));
	const FTransform WithHead = HeadRest && HeadNow ? HeadRest->Inverse() * *HeadNow : FTransform::Identity;
	// The faces are not all one size: hair stands a little off the head, and more so than the crop beneath it. Brows and beards stay on the skin.
	auto Swell = [this, HeadRest](const FString& Which)
	{
		return bFullHair && HeadRest ? AshenWear::Swell(Which, HeadRest->GetLocation()) : FTransform::Identity;
	};

	// A head is drawn in under a helm: whole under a closed one, at the back of the skull under the rest.
	const bool bClosed = Outfit.Contains(TEXT("aegreat")) || Outfit.Contains(TEXT("aeplague")), bHelmed = bClosed || Outfit.Contains(TEXT("aesallet")) || Outfit.Contains(TEXT("aeopen"));
	auto Tuck = [bClosed, bHelmed, HeadRest, &Swell](const FString& Which)
	{
		const bool bFace = Which.StartsWith(TEXT("hm")) || Which.StartsWith(TEXT("hf")), bBrow = Which.StartsWith(TEXT("kem")) || Which.StartsWith(TEXT("kef"));
		if (!bHelmed || !HeadRest || !(bFace || Which.StartsWith(TEXT("k"))) || (bBrow && !bClosed))
		{
			return Swell(Which);
		}
		const FVector Middle = HeadRest->GetLocation() + FVector(0.0, bClosed ? 1.0 : 9.5, 9.0), Size = bClosed ? FVector(0.84, 0.82, 0.86) : FVector(0.97, 0.90, 0.97);
		return Swell(Which) * FTransform(FQuat::Identity, Middle * (FVector::OneVector - Size), Size);
	};

	for (UStaticMeshComponent* Hair : LooseHair)
	{
		Hair->SetRelativeTransform(Tuck(Hair->GetStaticMesh()->GetName()) * WithHead);
	}
	for (UPoseableMeshComponent* Part : Parts)
	{
		const FString File = Part->GetSkinnedAsset() ? Part->GetSkinnedAsset()->GetName() : FString();
		// Hair and brows are tied to the chest in their files: they go with the head. Hats are refitted on it.
		const bool bHair = File.StartsWith(TEXT("k"));
		FTransform Hat;
		const bool bHat = AshenWear::HatFit(File, Hat);
		for (const FBoneLink& Link : Links)
		{
			const FTransform* Bone = Pose.Find(Link.Hero);
			const FTransform* Rest = HeroRest.Find(Link.Hero);
			if (Bone && Rest && (bHair || bHat))
			{
				Part->SetBoneTransformByName(Link.Hero, *Rest * (bHat ? Hat : Tuck(File)) * WithHead, EBoneSpaces::ComponentSpace);
			}
			else if (Bone && Rest && bHelmed && FCString::Strcmp(Link.Hero, TEXT("head")) == 0 && (File.StartsWith(TEXT("hm")) || File.StartsWith(TEXT("hf"))))
			{
				Part->SetBoneTransformByName(Link.Hero, *Rest * Tuck(File) * WithHead, EBoneSpaces::ComponentSpace);
			}
			else if (Bone)
			{
				Part->SetBoneTransformByName(Link.Hero, *Bone, EBoneSpaces::ComponentSpace);
			}
		}
		Part->RefreshBoneTransforms();
	}

	PlaceHands(Pose);
	Buckle();
	PlaceCape(Pose, Turns, DeltaTime);

	// What is carried goes with the body; at the hip it swings a little with the stride.
	const FTransform* TorsoNow = Pose.Find(TEXT("torso"));
	const FTransform* TorsoRest = HeroRest.Find(TEXT("torso"));
	if (const FQuat* Turn = Turns.Find(TEXT("torso")); Turn && TorsoNow && TorsoRest)
	{
		const float Stride = FMath::Clamp(Hero->GetVelocity().Size2D() / 450.f, 0.f, 1.f);
		const float Swing = Stride * 0.035f * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.f);
		if (Straps)
		{
			// The belt keeps with the hips.
			const FQuat Lie = FQuat(FVector::UpVector, -FMath::DegreesToRadians(ChestTwist)) * *Turn;
			Straps->SetRelativeLocationAndRotation(TorsoNow->GetLocation() - Lie.RotateVector(TorsoRest->GetLocation()), Lie);
		}
		for (const TPair<FName, TObjectPtr<USceneComponent>>& Each : Carries)
		{
			if (!Each.Value)
			{
				continue;
			}
			const FTransform At = CarryRest(Each.Key);
			const bool bHip = Each.Key == TEXT("Hip") || Each.Key == TEXT("HipBack") || Each.Key == TEXT("Loop") || Each.Key == TEXT("Front");
			if (!bHip && Cape && CapeLength > 0.f)
			{
				// On the back it lies on the cape, which it presses flat, and is square to the cloth.
				const double Off = At.GetLocation().Y;
				const FVector Along = At.GetRotation().GetAxisZ(), Edge = At.GetRotation().GetAxisX();
				const FQuat Flat = FRotationMatrix::MakeFromZX(FVector(Along.X, 0.0, Along.Z).GetSafeNormal(), FVector(Edge.X, 0.0, Edge.Z).GetSafeNormal(UE_SMALL_NUMBER, FVector::XAxisVector)).ToQuat();
				Each.Value->SetRelativeLocationAndRotation(CapeLie.TransformPosition(FVector(At.GetLocation().X, Off, At.GetLocation().Z)), CapeLie.GetRotation() * Flat);
				continue;
			}
			// The twist of a blow turns the chest, not the belt.
			const FQuat Lie = bHip ? FQuat(FVector::UpVector, -FMath::DegreesToRadians(ChestTwist)) * *Turn : *Turn;
			const FQuat Rock = bHip ? FQuat(FVector::XAxisVector, Swing) : FQuat::Identity;
			Each.Value->SetRelativeLocationAndRotation(TorsoNow->GetLocation() + Lie.RotateVector(At.GetLocation() - TorsoRest->GetLocation()), Lie * Rock * At.GetRotation());
		}
	}
}

void UAshenHeroBody::Perform(EAshenHold Hold, EAshenMove Move, int32 Step, float Time, const FQuat& Tilt, int32 After)
{
	Wanted = AshenMoves::Sample(Hold, Move, Step, Time, After);
	bQuick = Move == EAshenMove::Swing || Move == EAshenMove::Drink || Move == EAshenMove::Work;
	WeaponTilt = Tilt;
}

namespace
{
	/** From forward, right and up to the mesh, which faces +Y with the hero's right at -X. */
	FVector ToMesh(const FVector& V)
	{
		return FVector(-V.Y, V.X, V.Z);
	}

	// Where a haft sits in the closed hand: this far along it, and this far off the palm.
	constexpr float FistAlong = 8.f, FistOff = 3.63f;
}

void UAshenHeroBody::MindVault(ACharacter* Hero)
{
	const double Left = Hero ? AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) : 0.0;
	if (!Hero || Left <= 0.0 || !AshenCombat::IsAlive(Hero))
	{
		Vault = EVault::None;
		VaultAt = -1.f;
		Faced = Hero ? Hero->GetActorRotation().Yaw : 0.f;
		return;
	}
	if (VaultAt < 0.f)
	{
		// Just begun. With a foe near, one looks where the camera looks; otherwise, where one was going.
		VaultTakes = FMath::Max(Left, 0.15);
		const FVector Going = Hero->GetVelocity().Size2D() > 40.f ? Hero->GetVelocity() : Hero->GetLastMovementInputVector();
		VaultWay = Going.GetSafeNormal2D(UE_SMALL_NUMBER, Hero->GetActorForwardVector());
		VaultYaw = Hero->GetController() && AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 1000.f).Num() > 0 ? Hero->GetControlRotation().Yaw : Faced;
		const FVector Looks = FRotator(0.f, VaultYaw, 0.f).Vector();
		const double Along = FVector::DotProduct(Looks, VaultWay);
		const float Weight = AshenCombat::WeightOf(Hero);
		VaultHeft = Weight < 88.f ? 0 : Weight < 104.f ? 1 : 2;
		Vault = Along < -0.5 ? (VaultHeft == 0 ? EVault::Flip : EVault::Hop) : Along <= 0.5 ? (VaultHeft == 0 ? EVault::Aerial : EVault::Leap) : EVault::Roll;
	}
	VaultAt = FMath::Clamp(1.f - static_cast<float>(Left) / VaultTakes, 0.f, 1.f);
	if (Vault != EVault::Roll)
	{
		// The eyes stay on the foe.
		Hero->SetActorRotation(FRotator(0.f, VaultYaw, 0.f));
	}
	auto Ease = [](float From, float To, float At) { return FMath::SmoothStep(From, To, At); };
	const float U = VaultAt, Rise = FMath::Sin(PI * U);
	VaultTuck = Vault == EVault::Roll ? Ease(0.f, 0.24f, U) * (1.f - Ease(0.76f, 1.f, U)) : Vault == EVault::Flip ? 0.72f * Ease(0.12f, 0.34f, U) * (1.f - Ease(0.68f, 0.92f, U))
		: Vault == EVault::Aerial ? 0.1f * Rise : Vault == EVault::Hop ? 0.22f * Rise : 0.3f * Rise;
	VaultSplit = Vault == EVault::Aerial ? Rise : Vault == EVault::Leap ? 0.3f * Rise : 0.f;
}

void UAshenHeroBody::Tumble(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns)
{
	const AActor* Hero = GetOwner();
	const FTransform* Head = HeroRest.Find(TEXT("head"));
	if (Vault == EVault::None || !Hero || !Head)
	{
		return;
	}
	const double Tall = Head->GetLocation().Z * 1.14, U = VaultAt, Rise = FMath::Sin(PI * U), Less = VaultHeft == 2 ? 0.7 : VaultHeft == 1 ? 0.88 : 1.0;
	// How far round, how high the middle of the body, and about what height it turns.
	double Round = 0.0, Middle = 0.5, About = 0.5;
	switch (Vault)
	{
	case EVault::Roll: Round = FMath::SmoothStep(0.06, 0.92, U) * 2.0 * PI; Middle = 0.5 - 0.165 * VaultTuck + 0.05 * FMath::Sin(PI * FMath::Min(1.0, U * 3.2)); About = 0.5 - 0.03 * VaultTuck; break;
	case EVault::Flip: Round = FMath::SmoothStep(0.10, 0.90, U) * 2.0 * PI; Middle = 0.5 + 0.40 * Rise; break;
	case EVault::Aerial: Round = FMath::SmoothStep(0.08, 0.92, U) * 2.0 * PI; Middle = 0.5 + 0.26 * Rise; break;
	case EVault::Hop: Round = -0.22 * Rise * Less; Middle = 0.5 + 0.13 * Rise * Less; break;
	default: Round = 0.30 * Rise * Less; Middle = 0.5 + 0.21 * Rise * Less; break;
	}
	// The way it goes, in the mesh, which faces +Y with the hero's right at -X.
	const FVector Own = Hero->GetActorRotation().UnrotateVector(VaultWay);
	const FVector Way = FVector(-Own.Y, Own.X, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector(0.0, 1.0, 0.0));
	const FQuat Over(FVector::CrossProduct(FVector::UpVector, Way).GetSafeNormal(), Round);
	const FVector Pivot(0.0, 0.15 * VaultTuck * Tall, About * Tall), Lift(0.0, 0.0, (Middle - About) * Tall);
	for (TPair<FName, FTransform>& Each : Pose)
	{
		Each.Value.SetLocation(Pivot + Lift + Over.RotateVector(Each.Value.GetLocation() - Pivot));
		Each.Value.SetRotation(Over * Each.Value.GetRotation());
		if (FQuat* Turn = Turns.Find(Each.Key))
		{
			*Turn = Over * *Turn;
		}
	}
}

void UAshenHeroBody::PlantFeet(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns)
{
	// The hips have moved over the feet: the feet stay where they stood, and the knees give.
	if (FMath::Abs(Driven) < 0.02f)
	{
		return;
	}
	const FVector Back(0.0, -15.0 * Driven, 4.5 * FMath::Abs(Driven));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FName Thigh(Side ? TEXT("thR") : TEXT("thL")), Shin(Side ? TEXT("shR") : TEXT("shL")), Foot(Side ? TEXT("ftR") : TEXT("ftL"));
		if (!Pose.Contains(Thigh) || !Pose.Contains(Shin) || !Pose.Contains(Foot))
		{
			continue;
		}
		const FVector Hip = Pose[Thigh].GetLocation(), Knee = Pose[Shin].GetLocation(), Ankle = Pose[Foot].GetLocation();
		const double First = FVector::Dist(Hip, Knee), Second = FVector::Dist(Knee, Ankle);
		const FVector Target = Ankle + Back;
		const FVector Toward = (Target - Hip).GetSafeNormal();
		const double Far = FMath::Clamp(FVector::Dist(Hip, Target), FMath::Abs(First - Second) + 0.5, First + Second - 0.1);
		const double Cos = FMath::Clamp((First * First + Far * Far - Second * Second) / (2.0 * First * Far), -1.0, 1.0);
		// Knees bend forward, a little out.
		FVector Pole = Knee - (Hip + Ankle) * 0.5 + FVector(Side ? -2.0 : 2.0, 8.0, 0.0);
		Pole = (Pole - Toward * FVector::DotProduct(Pole, Toward)).GetSafeNormal(UE_SMALL_NUMBER, FVector(0.0, 1.0, 0.0));
		const FVector NewKnee = Hip + (Toward * Cos + Pole * FMath::Sqrt(1.0 - Cos * Cos)) * First, NewAnkle = Hip + Toward * Far;
		const FQuat Upper = FQuat::FindBetweenVectors(Knee - Hip, NewKnee - Hip);
		const FQuat Lower = FQuat::FindBetweenVectors(Upper.RotateVector(Ankle - Knee), NewAnkle - NewKnee) * Upper;
		Pose[Thigh].SetRotation(Upper * Pose[Thigh].GetRotation());
		Turns[Thigh] = Upper * Turns[Thigh];
		Pose[Shin].SetLocation(NewKnee);
		Pose[Shin].SetRotation(Lower * Pose[Shin].GetRotation());
		Turns[Shin] = Lower * Turns[Shin];
		// The sole stays flat on what it stood on.
		Pose[Foot].SetLocation(NewAnkle);
	}
}

void UAshenHeroBody::PlaceArms(TMap<FName, FTransform>& Pose, TMap<FName, FQuat>& Turns, float DeltaTime)
{
	const FTransform* Torso = Pose.Find(TEXT("torso"));
	if (!Torso || !Pose.Contains(TEXT("uaL")) || !Pose.Contains(TEXT("uaR")))
	{
		return;
	}
	const float Ease = bQuick ? 30.f : 12.f;
	ChestTwist = FMath::Lerp(ChestTwist, Wanted.Twist, 1.f - FMath::Exp(-Ease * DeltaTime));
	HeadBack = FMath::FInterpTo(HeadBack, Wanted.HeadBack, DeltaTime, 12.f);

	// The chest turns, carrying the head and arms; the legs stay with the walk.
	const FVector Pivot = Torso->GetLocation();
	const FQuat Twist(FVector::UpVector, FMath::DegreesToRadians(ChestTwist));
	auto TurnAbout = [&Pose, &Turns](const TCHAR* Bone, const FVector& About, const FQuat& By)
	{
		if (FTransform* At = Pose.Find(Bone))
		{
			At->SetLocation(About + By.RotateVector(At->GetLocation() - About));
			At->SetRotation(By * At->GetRotation());
			Turns[Bone] = By * Turns[Bone];
		}
	};
	for (const TCHAR* Bone : { TEXT("torso"), TEXT("head"), TEXT("uaL"), TEXT("faL"), TEXT("hdL"), TEXT("uaR"), TEXT("faR"), TEXT("hdR") })
	{
		TurnAbout(Bone, Pivot, Twist);
	}
	if (Pose.Contains(TEXT("head")))
	{
		// The eyes stay on the foe while the shoulders turn.
		TurnAbout(TEXT("head"), Pose[TEXT("head")].GetLocation(), FQuat(FVector::UpVector, FMath::DegreesToRadians(-0.72f * ChestTwist)));
	}
	if (HeadBack > 0.1f && Pose.Contains(TEXT("head")))
	{
		const float Angle = FMath::DegreesToRadians(HeadBack);
		TurnAbout(TEXT("head"), Pose[TEXT("head")].GetLocation(),
			FQuat::FindBetweenNormals(FVector::UpVector, FVector(0.0, -FMath::Sin(Angle), FMath::Cos(Angle))));
	}

	const FVector Middle = (Pose[TEXT("uaL")].GetLocation() + Pose[TEXT("uaR")].GetLocation()) / 2.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		const FAshenHandPose& Want = bLeft ? Wanted.Left : Wanted.Right;
		FArm& Now = ArmNow[Side];
		if (Want.bUse)
		{
			const FVector At = Twist.RotateVector(ToMesh(Want.At));
			const FVector Haft = Twist.RotateVector(ToMesh(Want.Haft));
			const FVector Edge = Twist.RotateVector(ToMesh(Want.Edge));
			const FVector Thumb = Twist.RotateVector(ToMesh(Want.Thumb));
			if (Now.Weight <= 0.01f)
			{
				Now.At = At;
				Now.Haft = Haft;
				Now.Edge = Edge;
				Now.Thumb = Thumb;
			}
			const float Share = 1.f - FMath::Exp(-Ease * DeltaTime);
			Now.At = FMath::Lerp(Now.At, At, Share);
			Now.Haft = FMath::Lerp(Now.Haft, Haft, Share).GetSafeNormal(UE_SMALL_NUMBER, Haft);
			Now.Edge = FMath::Lerp(Now.Edge, Edge, Share).GetSafeNormal(UE_SMALL_NUMBER, Edge);
			Now.Thumb = FMath::Lerp(Now.Thumb, Thumb, Share).GetSafeNormal(UE_SMALL_NUMBER, Thumb);
		}
		Now.Weight = FMath::FInterpConstantTo(Now.Weight, Want.bUse ? 1.f : 0.f, DeltaTime, 6.f);
		if (Now.Weight <= 0.01f)
		{
			continue;
		}

		const FName Upper(bLeft ? TEXT("uaL") : TEXT("uaR")), Fore(bLeft ? TEXT("faL") : TEXT("faR")), Wrist(bLeft ? TEXT("hdL") : TEXT("hdR"));
		if (!Pose.Contains(Fore) || !Pose.Contains(Wrist))
		{
			continue;
		}
		const FVector Shoulder = Pose[Upper].GetLocation();
		const FVector Elbow = Pose[Fore].GetLocation(), Hand = Pose[Wrist].GetLocation();
		const float First = FVector::Dist(Shoulder, Elbow), Second = FVector::Dist(Elbow, Hand);
		// Elbows bend down, back and out.
		const FVector Pole = ToMesh(FVector(-0.45, bLeft ? -0.7 : 0.7, -0.6));
		const FVector Fist = Middle + Now.At;

		// The wrist that puts the fist there depends on how the forearm lies, so it is found twice.
		FVector Lies = (Fist - Shoulder).GetSafeNormal(), NewElbow = Elbow, NewHand = Hand;
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			const FRotator Turn = FRotationMatrix::MakeFromZX(Now.Thumb, Lies).Rotator();
			const FVector Target = Fist - Turn.RotateVector(FVector(FistAlong, bLeft ? FistOff : -FistOff, 0.f));
			const FVector Toward = (Target - Shoulder).GetSafeNormal();
			const float Far = FMath::Clamp(FVector::Dist(Shoulder, Target), FMath::Abs(First - Second) + 0.5f, First + Second - 0.5f);
			const float Cos = FMath::Clamp((First * First + Far * Far - Second * Second) / (2.f * First * Far), -1.f, 1.f);
			const FVector Out = (Pole - Toward * FVector::DotProduct(Pole, Toward)).GetSafeNormal();
			NewElbow = Shoulder + (Toward * Cos + Out * FMath::Sqrt(1.f - Cos * Cos)) * First;
			NewHand = Shoulder + Toward * Far;
			Lies = (NewHand - NewElbow).GetSafeNormal();
		}
		NewElbow = FMath::Lerp(Elbow, NewElbow, Now.Weight);
		NewHand = FMath::Lerp(Hand, NewHand, Now.Weight);

		// Each bone turns the least it must from where the animation had it.
		const FQuat Raise = FQuat::FindBetweenVectors(Elbow - Shoulder, NewElbow - Shoulder);
		const FQuat Bend = FQuat::FindBetweenVectors(Raise.RotateVector(Hand - Elbow), NewHand - NewElbow);
		const FVector Upright = (NewElbow - Shoulder).GetSafeNormal(), Along = (NewHand - NewElbow).GetSafeNormal();
		auto Set = [&Pose, &Turns](const FName Bone, const FVector& At, const FQuat& By)
		{
			Pose[Bone].SetLocation(At);
			Pose[Bone].SetRotation(By * Pose[Bone].GetRotation());
			Turns[Bone] = By * Turns[Bone];
		};
		Set(Upper, Shoulder, Raise);
		Set(Fore, Shoulder + Upright * First, Bend * Raise);
		Set(Wrist, Shoulder + Upright * First + Along * Second, Bend * Raise);
	}
}

void UAshenHeroBody::PlaceHands(const TMap<FName, FTransform>& Pose)
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* Mannequin = Hero->GetMesh();
	auto Now = [Mannequin](const TCHAR* Bone) { return Mannequin->GetSocketTransform(Bone, RTS_Component); };
	for (int32 Side = 0; Side < Hands.Num(); ++Side)
	{
		const bool bLeft = Side == 0;
		const FTransform* Wrist = Pose.Find(bLeft ? TEXT("hdL") : TEXT("hdR"));
		const FTransform* Elbow = Pose.Find(bLeft ? TEXT("faL") : TEXT("faR"));
		if (!Wrist || !Elbow)
		{
			continue;
		}
		const FName Socket(bLeft ? TEXT("HandGrip_L") : TEXT("HandGrip_R"));
		const TObjectPtr<USceneComponent>* Grip = Grips.Find(Socket);
		const bool bOwn = Grip && (*Grip)->GetNumChildrenComponents() > 0;
		// A second hand on a haft closes round it too.
		const FArm& Posed = ArmNow[Side];
		const bool bHolding = bOwn || Posed.Weight > 0.5f;

		const FString Name = FString::Printf(TEXT("hand_%s_%s"), bHolding ? TEXT("grip") : TEXT("relax"), bLeft ? TEXT("L") : TEXT("R"));
		UStaticMesh* Fine = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/Fine/%s_fine/StaticMeshes/%s_fine.%s_fine"), *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UStaticMesh* Mesh = Fine ? Fine : AshenModels::Pack(TEXT("Hands"), *Name);
		if (Hands[Side]->GetStaticMesh() != Mesh)
		{
			UMaterialInterface* Kept = Hands[Side]->GetStaticMesh() ? Hands[Side]->GetMaterial(0) : nullptr;
			Hands[Side]->SetStaticMesh(Mesh);
			if (Cast<UMaterialInstanceDynamic>(Kept))
			{
				Hands[Side]->SetMaterial(0, Kept);
			}
		}

		if (Gloves.IsValidIndex(Side))
		{
			UStaticMesh* Worn = nullptr;
			if (!GloveKind.IsEmpty())
			{
				const FString Glove = FString::Printf(TEXT("glove_%s_%s_%s"), *GloveKind, bHolding ? TEXT("grip") : TEXT("relax"), bLeft ? TEXT("L") : TEXT("R"));
				Worn = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Heroes/Gloves/%s/StaticMeshes/%s.%s"), *Glove, *Glove, *Glove), nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
			if (Gloves[Side]->GetStaticMesh() != Worn)
			{
				Gloves[Side]->SetStaticMesh(Worn);
				if (Worn && GlovePaint)
				{
					Gloves[Side]->SetMaterial(0, GlovePaint);
				}
			}
			// Fingers show only where the glove leaves them bare.
			Hands[Side]->SetVisibility(!Worn || GloveKind == TEXT("wrap") || GloveKind == TEXT("bracer"));
		}

		const FVector Forearm = (Wrist->GetLocation() - Elbow->GetLocation()).GetSafeNormal();
		// The thumb side follows the haft when holding, and faces forward when not.
		const FTransform Held = Mannequin->GetSocketTransform(Socket, RTS_Component);
		FVector Thumb = bHolding ? Held.GetRotation().GetAxisZ() : FVector(0.f, 1.f, 0.25f);
		Thumb = FMath::Lerp(Thumb, Posed.Thumb, Posed.Weight).GetSafeNormal(UE_SMALL_NUMBER, Posed.Thumb);
		const FRotator Turn = FRotationMatrix::MakeFromZX(Thumb, Forearm).Rotator();
		Hands[Side]->SetRelativeLocationAndRotation(Wrist->GetLocation(), Turn);

		if (bHolding && Grip)
		{
			const FVector Fist = Wrist->GetLocation() + Turn.RotateVector(FVector(FistAlong, bLeft ? FistOff : -FistOff, 0.f));
			// What is held runs along the grip, with its edge or head (+X) to the knuckles.
			FVector Knuckles = Forearm;
			const int32 Finger = Mannequin->GetBoneIndex(bLeft ? TEXT("middle_01_l") : TEXT("middle_01_r"));
			if (Finger != INDEX_NONE)
			{
				Knuckles = (Now(bLeft ? TEXT("middle_01_l") : TEXT("middle_01_r")).GetLocation()
					- Now(bLeft ? TEXT("hand_l") : TEXT("hand_r")).GetLocation()).GetSafeNormal();
			}
			FQuat Lie = FRotationMatrix::MakeFromZX(Thumb, Knuckles).ToQuat();
			if (Posed.Weight > 0.f)
			{
				// Posed, the weapon points where the move says, whatever the model's own tilt in the grip.
				const FQuat Meant = FRotationMatrix::MakeFromZX(Posed.Haft, Posed.Edge).ToQuat() * (bLeft ? FQuat::Identity : WeaponTilt.Inverse());
				Lie = FQuat::Slerp(Lie, Meant, Posed.Weight);
			}
			(*Grip)->SetRelativeLocationAndRotation(Fist, Lie);
		}
	}
}

void UAshenHeroBody::Knock(const FVector& Way, float Hard)
{
	// The mesh faces +Y and the actor +X: a push from the front tips the body back.
	const FVector Own = GetOwner()->GetActorRotation().UnrotateVector(Way.GetSafeNormal2D());
	ReelSpeed += FVector2D(-Own.Y, Own.X) * FMath::Clamp(Hard, 0.1f, 1.4f) * 5.2;
}
