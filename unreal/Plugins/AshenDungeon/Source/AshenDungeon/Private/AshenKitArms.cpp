#include "AshenKitComponent.h"
#include "AshenMeter.h"

#include "AshenCombat.h"
#include "AshenFloor.h"
#include "AshenHeroBody.h"
#include "AshenModels.h"
#include "AshenMonster.h"
#include "AshenSave.h"
#include "AshenSparks.h"
#include "AshenTown.h"
#include "AshenVoice.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// What the hero holds, wears at the hip and carries on the back; and how a fight's rhythm builds, as in Ashen Descent.

namespace
{
	/** Each shape's own model, and how many styles of it there are. */
	struct FShape { const TCHAR* Word; const TCHAR* File; int32 Styles; };
	const FShape Shapes[] = {
		{ TEXT("Greatsword"), TEXT("gs"), 8 }, { TEXT("Scythe"), TEXT("sc"), 7 }, { TEXT("Short Sword"), TEXT("ss"), 7 }, { TEXT("Halberd"), TEXT("hl"), 8 },
		{ TEXT("Warcleaver"), TEXT("ga"), 3 }, { TEXT("Greataxe"), TEXT("ga"), 3 }, { TEXT("War Maul"), TEXT("gm"), 3 }, { TEXT("Berserker Axe"), TEXT("ax"), 7 }, { TEXT("War Axe"), TEXT("ax"), 7 },
		{ TEXT("Warhammer"), TEXT("wh"), 4 }, { TEXT("Oathhammer"), TEXT("wh"), 4 }, { TEXT("Mace"), TEXT("mc"), 8 }, { TEXT("Spear"), TEXT("sp"), 8 },
		{ TEXT("Holy Blade"), TEXT("hb"), 4 }, { TEXT("Stiletto"), TEXT("sl"), 3 }, { TEXT("Shiv"), TEXT("sv"), 3 }, { TEXT("Dagger"), TEXT("dg"), 10 }, { TEXT("Kris"), TEXT("dg"), 10 }, { TEXT("Sai"), TEXT("dg"), 10 }, { TEXT("Knife"), TEXT("dg"), 10 },
		{ TEXT("Dirk"), TEXT("dg"), 10 }, { TEXT("Skull Staff"), TEXT("sk"), 3 }, { TEXT("Staff"), TEXT("st"), 14 }, { TEXT("Wand"), TEXT("wd"), 4 },
		{ TEXT("Crossbow"), TEXT("xb"), 3 }, { TEXT("Repeater"), TEXT("xb"), 3 }, { TEXT("Shortbow"), TEXT("sb"), 4 }, { TEXT("Warbow"), TEXT("wb"), 3 }, { TEXT("Dragonhorn"), TEXT("wb"), 3 }, { TEXT("Longbow"), TEXT("lb"), 5 },
		{ TEXT("Longsword"), TEXT("sw"), 14 }, { TEXT("Sword"), TEXT("sw"), 14 } };

	const FShape* ShapeOf(const FString& Base)
	{
		for (const FShape& Each : Shapes)
		{
			if (Base.Contains(Each.Word))
			{
				return &Each;
			}
		}
		return nullptr;
	}

	/** Plain pieces are the plain style; better ones each settle on one of the others. */
	int32 StyleOf(const FAshenItem& Item, int32 Styles)
	{
		FString Plain = Item.Name;
		int32 Plus;
		if (Plain.FindChar(TEXT('+'), Plus))
		{
			Plain.LeftInline(Plus - 1);
		}
		return Item.Rarity == 0 && !Item.Forged ? 0 : static_cast<int32>(GetTypeHash(Plain + FString::FromInt(Item.Level)) % FMath::Max(Styles, 1));
	}

	struct FSwing { const TCHAR* Path; const TCHAR* Gauge; const TCHAR* Name; float Damage, Radius, Stun, Slow, Mend, Knock, Rot; bool bAt; };
	// Ashen Descent's own finishers: how many blows' worth, how wide, and what else each does.
	const FSwing Finishers[] = {
		{ TEXT("Berserker"), TEXT("Rage"), TEXT("Bloodsplit"), 2.2f, 80, 0, 0, 0, 0, 3, false }, { TEXT("Guardian"), TEXT("Resolve"), TEXT("Shield Crash"), 1.2f, 70, 1.6f, 0, 0, 0, 0, false },
		{ TEXT("Skald"), TEXT("Verse"), TEXT("Anthem Strike"), 1.2f, 70, 0, 0, 0.12f, 0, 0, false }, { TEXT("Ironclad"), TEXT("Frost Edge"), TEXT("Rime Counter"), 1.4f, 70, 0, 3, 0, 0, 0, false },
		{ TEXT("Red Mage"), TEXT("Mana Balance"), TEXT("Enchanted Riposte"), 2.4f, 60, 0, 0, 0, 0, 0, true }, { TEXT("Green Mage"), TEXT("Breeze"), TEXT("Gale Lash"), 1.2f, 90, 0, 0, 0.1f, 70, 0, false },
		{ TEXT("Black Mage"), TEXT("Astral Fire"), TEXT("Foul"), 3.f, 75, 0, 0, 0, 0, 0, true }, { TEXT("White Mage"), TEXT("Lilies"), TEXT("Holy"), 1.2f, 90, 1.2f, 0, 0.22f, 0, 0, false },
		{ TEXT("Tidebinder"), TEXT("Tide"), TEXT("Undertow"), 1.2f, 110, 0, 0, 0.08f, -1, 0, false }, { TEXT("Spellblade"), TEXT("Charge"), TEXT("Skyfall"), 2.2f, 70, 0.8f, 0, 0, 0, 0, false },
		{ TEXT("Assassin"), TEXT("Shadow Marks"), TEXT("Death Mark"), 3.f, 40, 0, 0, 0, 0, 2, true }, { TEXT("Trickster"), TEXT("Feint"), TEXT("Sleight"), 1.8f, 70, 0.6f, 2.5f, 0, 0, 0, false },
		{ TEXT("Duskwarden"), TEXT("Umbra"), TEXT("Nightfall"), 1.2f, 90, 1.2f, 2, 0, 0, 0, false }, { TEXT("Hexweaver"), TEXT("Hex"), TEXT("Malediction"), 1.f, 110, 0, 2, 0, 0, 4, true },
		{ TEXT("Crusader"), TEXT("Zeal"), TEXT("Judgement"), 1.8f, 80, 0.8f, 0, 0.06f, 0, 0, false }, { TEXT("Warden"), TEXT("Oath"), TEXT("Shield of Faith"), 1.f, 80, 1.4f, 0, 0.12f, 0, 0, false },
		{ TEXT("Inquisitor"), TEXT("Verdict"), TEXT("Sentence"), 2.6f, 60, 0.6f, 0, 0, 0, 0, true }, { TEXT("Hearthkeeper"), TEXT("Hearth"), TEXT("Warmth"), 0.6f, 120, 0, 0, 0.25f, 0, 0, false },
		{ TEXT("Hunter"), TEXT("Focus"), TEXT("Rapid Volley"), 2.6f, 50, 0, 0, 0, 0, 0, true }, { TEXT("Stormcaller"), TEXT("Swell"), TEXT("Cloudburst"), 2.2f, 80, 0.8f, 0, 0, 0, 0, true },
		{ TEXT("Beastwarden"), TEXT("Bond"), TEXT("Pack Call"), 1.6f, 80, 1.f, 0, 0.06f, 0, 0, true }, { TEXT("Windwalker"), TEXT("Flow"), TEXT("Cyclone Kick"), 1.6f, 90, 0, 0, 0.08f, 80, 0, false },
		{ TEXT("Lich"), TEXT("Souls"), TEXT("Death Coil"), 2.4f, 60, 0, 0, 0.12f, 0, 0, true }, { TEXT("Plaguebearer"), TEXT("Blight"), TEXT("Contagion"), 0.8f, 130, 0, 2, 0, 0, 5, true },
		{ TEXT("Rimeseer"), TEXT("Frost Ward"), TEXT("Ice Lance"), 1.6f, 60, 0, 3, 0.15f, 0, 0, true }, { TEXT("Soulbinder"), TEXT("Bound Souls"), TEXT("Soul Tether"), 1.4f, 90, 0, 0, 0.15f, -1, 0, true },
		{ TEXT("Spiritcaller"), TEXT("Spirits"), TEXT("Spirit Bolt"), 1.f, 80, 0, 0, 0.25f, 0, 0, true }, { TEXT("Warchanter"), TEXT("Chant"), TEXT("Drum Call"), 1.2f, 100, 0.6f, 0, 0.12f, 0, 0, false },
		{ TEXT("Earthshaker"), TEXT("Tremor"), TEXT("Fault Line"), 2.2f, 100, 1.f, 0, 0, 0, 0, false }, { TEXT("Stormwall"), TEXT("Charge Field"), TEXT("Thunderclap"), 1.4f, 90, 1.4f, 0, 0, 0, 0, false },
		{ TEXT("Stonemender"), TEXT("Stone Skin"), TEXT("Pebble Shield"), 0.8f, 90, 0, 2, 0.22f, 0, 0, false } };

	const FSwing* FinisherOf(FName Path, const FString& Called)
	{
		const FString Plain = Path.ToString().Replace(TEXT(" "), TEXT(""));
		for (const FSwing& Each : Finishers)
		{
			if (Plain == FString(Each.Path).Replace(TEXT(" "), TEXT("")) || Called == Each.Path)
			{
				return &Each;
			}
		}
		return nullptr;
	}
}

UStaticMeshComponent* UAshenKitComponent::Hang(UStaticMesh* Mesh, USceneComponent* From, const FTransform& At)
{
	if (!Mesh || !From)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner());
	Piece->SetStaticMesh(Mesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetupAttachment(From);
	Piece->RegisterComponent();
	Piece->SetRelativeTransform(At);
	Piece->SetVisibility(!bBare);
	return Piece;
}

void UAshenKitComponent::HangScabbard(const TCHAR* Cut, FName Place, float Length)
{
	UAshenGame* Game = UAshenGame::Get(this);
	USceneComponent* From = HeroBody ? HeroBody->Carry(Place) : nullptr;
	if (!Game || !From)
	{
		return;
	}
	const FAshenSheath& Sheath = Game->Hero().Sheath;
	const FAshenMaterial* Body = UAshenGame::MaterialOf(Sheath.Body), *Trim = UAshenGame::MaterialOf(Sheath.Trim);
	const FString Sort = Body ? Body->Sort() : FString(TEXT("leather"));
	const TCHAR* Stuff = Sort == TEXT("metal") ? TEXT("met") : Sort == TEXT("wood") ? TEXT("wod") : Sheath.Body == TEXT("drakehide") || Sheath.Body == TEXT("rawhide") ? TEXT("hid") : TEXT("lea");
	static const TCHAR* Designs[] = { TEXT("kn"), TEXT("dw"), TEXT("ea"), TEXT("go"), TEXT("no"), TEXT("rg"), TEXT("ru"), TEXT("sy"), TEXT("ve"), TEXT("dr"), TEXT("ni"), TEXT("ot"), TEXT("re") };
	static const TCHAR* Chapes[] = { TEXT("shoe"), TEXT("dw"), TEXT("ea"), TEXT("go"), TEXT("fleur"), TEXT("rg"), TEXT("facet"), TEXT("sy"), TEXT("ve"), TEXT("claw"), TEXT("needle"), TEXT("ot"), TEXT("leaf") };
	const int32 Design = FMath::Clamp(Sheath.Design, 0, static_cast<int32>(UE_ARRAY_COUNT(Designs)) - 1);
	// The models are cut for a blade 104 long and run down from the throat; the anchor runs the way the blade does.
	const bool bGreat = FCString::Strcmp(Cut, TEXT("gs")) == 0;
	const FVector Size(bGreat ? 0.85f : 0.6f, bGreat ? 1.15f : 1.f, Length / 104.f);
	const FTransform At(FRotator(0.f, 0.f, 180.f), FVector::ZeroVector, Size);
	auto Paint = [](UStaticMeshComponent* Piece, const FLinearColor& Hide, const FLinearColor& Metal)
	{
		if (!Piece)
		{
			return;
		}
		for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
		{
			// The files' second colour is always the fittings.
			const FString Name = Piece->GetMaterialSlotNames().IsValidIndex(Slot) ? Piece->GetMaterialSlotNames()[Slot].ToString() : FString();
			if (UMaterialInterface* Base = Piece->GetMaterial(Slot))
			{
				UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Piece);
				const bool bFitting = Name.StartsWith(TEXT("m2"));
				Own->SetVectorParameterValue(TEXT("BaseColorFactor"), bFitting ? Metal : Name.StartsWith(TEXT("m3")) ? Hide * 0.45f : Name.StartsWith(TEXT("m1")) ? Hide * 0.65f : Hide);
				Piece->SetMaterial(Slot, Own);
			}
		}
	};
	const FLinearColor Hide = (Body ? FLinearColor(FColor::FromHex(Body->Colour)) : FLinearColor(0.2f, 0.08f, 0.03f)) * 0.55f, Metal = Trim ? FLinearColor(FColor::FromHex(Trim->Colour)) : FLinearColor(0.4f, 0.42f, 0.45f);
	HeroBody->BeltHide = Hide;
	HeroBody->BeltMetal = Metal;
	HeroBody->Sheathed(Place, Length);
	for (const FString& Name : { FString::Printf(TEXT("sb_%s_%s"), Stuff, Cut), FString::Printf(TEXT("sd_%s_%s"), Designs[Design], Cut), FString::Printf(TEXT("sc_%s_%s"), Chapes[Design], Cut) })
	{
		if (UStaticMeshComponent* Piece = Hang(AshenModels::Pack(TEXT("Items"), *Name), From, At))
		{
			Paint(Piece, Hide, Metal);
			Carried.Add(Piece);
		}
	}
}

const FAshenItem* UAshenKitComponent::Carries(FName Slot) const
{
	UAshenGame* Game = UAshenGame::Get(this);
	return Game ? Game->WornIn(Slot) : nullptr;
}

void UAshenKitComponent::DressArms()
{
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Pieces : { &WeaponPieces, &ShieldPieces, &Carried, &Strings })
	{
		for (UStaticMeshComponent* Piece : *Pieces)
		{
			if (Piece)
			{
				Piece->DestroyComponent();
			}
		}
		Pieces->Reset();
	}
	Bow = nullptr;
	if (HeroBody)
	{
		HeroBody->Unsheathed();
	}

	UAshenGame* Game = UAshenGame::Get(this);
	const FName Model = WeaponNames[Weapon];
	const FName Right(TEXT("HandGrip_R")), Left(TEXT("HandGrip_L"));
	const FAshenItem* Item = Carries(TEXT("Weapon"));
	const FAshenItem* Off = Carries(TEXT("Offhand"));
	const FString Base = Item ? Item->Base : FString();
	const TCHAR* Fallback = Model == TEXT("Greataxe") ? TEXT("ga0") : Model == TEXT("Daggers") ? TEXT("dg0") : Model == TEXT("Staff") ? TEXT("st0") : Model == TEXT("Wand") ? TEXT("wd0")
		: Model == TEXT("Spear") ? TEXT("sp0") : Model == TEXT("Bow") ? TEXT("lb0") : Model == TEXT("Crossbow") ? TEXT("xb0") : TEXT("sw0");
	const FShape* Shape = Item && Item->Model == Model ? ShapeOf(Base) : nullptr;
	FString File = Shape ? FString::Printf(TEXT("%s%d"), Shape->File, StyleOf(*Item, Shape->Styles)) : FString(Fallback);
	UStaticMesh* Mesh = Base == TEXT("Orb") || Model == TEXT("Orb") ? AshenModels::Pack(TEXT("Basic"), TEXT("wand_orb")) : AshenModels::Pack(TEXT("Weapons"), *File);
	// A relic has a shape of its own, held as its kind is.
	auto RelicOf = [](const FAshenItem* Piece) -> UStaticMesh*
	{
		const FString Id = Piece && !Piece->Relic.IsNone() ? Piece->Relic.ToString() : FString();
		return Id.IsEmpty() || Id.StartsWith(TEXT("R_")) ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Monsters/%s/%s/StaticMeshes/%s.%s"), *Id, *Id, *Id, *Id), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	const bool bRelic = RelicOf(Item) != nullptr;
	Mesh = bRelic ? RelicOf(Item) : Mesh;
	if (!Mesh)
	{
		File = Fallback;
		Mesh = AshenModels::Pack(TEXT("Weapons"), Fallback);
	}
	const FString Kind = File.Left(2);
	auto Is = [&Kind](std::initializer_list<const TCHAR*> Kinds)
	{
		for (const TCHAR* Each : Kinds)
		{
			if (Kind == Each)
			{
				return true;
			}
		}
		return false;
	};
	const bool bCrossbow = Is({ TEXT("xb") }), bBow = Is({ TEXT("lb"), TEXT("sb"), TEXT("wb") }), bStaff = Is({ TEXT("st"), TEXT("sk") }), bDagger = Is({ TEXT("dg"), TEXT("sl"), TEXT("sv") }),
		bSword = Is({ TEXT("sw"), TEXT("ss"), TEXT("hb") }), bGreat = Is({ TEXT("gs") }), bPole = Is({ TEXT("sp"), TEXT("hl"), TEXT("sc"), TEXT("ga"), TEXT("gm") }), bWand = Is({ TEXT("wd") }) || Model == TEXT("Orb") || Model == TEXT("Wand");
	const bool bTwin = Off && (Off->Second || Off->Class == TEXT("Rogue"));
	HoldTilt = bStaff || Kind == TEXT("sc") ? FQuat(FRotator(65.f, 0.f, 0.f)) : FQuat::Identity;
	Hold = bBow ? EAshenHold::Bow : bCrossbow ? EAshenHold::Crossbow : bStaff ? EAshenHold::Staff : bWand ? EAshenHold::Wand : Kind == TEXT("sc") ? EAshenHold::Scythe : bGreat ? EAshenHold::TwoSword
		: Is({ TEXT("ga"), TEXT("gm") }) ? EAshenHold::TwoAxe : Is({ TEXT("sp"), TEXT("hl") }) ? EAshenHold::Spear : bTwin ? EAshenHold::Daggers : EAshenHold::OneHand;
	const FBox Bounds = Mesh ? Mesh->GetBoundingBox() : FBox(FVector(-3.0), FVector(3.0, 3.0, 60.0));
	// An axe or a mace short enough hangs head up through a ring on the belt; anything longer would stand in the shoulder, and goes on the back.
	const float Tall = static_cast<float>(Bounds.GetSize().Z) * (bRelic ? 0.66f : 1.f);
	const FName Place = bSword ? TEXT("Hip") : bDagger ? TEXT("HipBack") : bWand ? TEXT("Front") : bGreat ? TEXT("Blade") : bPole || bStaff || bBow || bCrossbow ? TEXT("Back") : Tall > 72.f ? TEXT("Back") : TEXT("Loop");
	bOnBack = Place == TEXT("Back") || Place == TEXT("Blade");

	// How it sits in the fist: a blade's own origin is at its guard, so it is lifted until the hand is on the grip.
	const FQuat Upright(FRotator(65.f, 0.f, 0.f));
	FTransform InHand;
	if (bStaff)
	{
		InHand = FTransform(Upright * FQuat(FRotator(0.f, 90.f, 0.f)), Upright.RotateVector(FVector(0.f, 0.f, 2.f)));
	}
	else if (Kind == TEXT("sc"))
	{
		InHand = FTransform(Upright * FQuat(FRotator(0.f, 180.f, 0.f)));
	}
	else if (bGreat)
	{
		InHand.SetLocation(FVector(0.f, 0.f, 4.f));
	}
	else if (bSword || bDagger)
	{
		InHand.SetLocation(FVector(0.f, 0.f, 6.5f));
	}
	if (bRelic)
	{
		// They were made for the giants of the painted page: brought down to a hand.
		InHand.SetScale3D(FVector(0.66));
		if (bSword || bDagger || bGreat)
		{
			InHand.SetLocation(FVector::ZeroVector);
		}
	}
	USceneComponent* Hand = HeroBody ? HeroBody->Grip(bBow ? Left : Right) : nullptr;
	USceneComponent* Rides = HeroBody ? HeroBody->Carry(Place) : nullptr;
	// Slung on the back it lies by its haft or its limbs: a broad head may press in a little.
	const float Scale_ = bRelic ? 0.66f : 1.f, Inner = FMath::Clamp(static_cast<float>(Bounds.Max.Y) * Scale_, 0.5f, 4.f), Outer = FMath::Clamp(static_cast<float>(-Bounds.Min.Y) * Scale_, 0.5f, 4.f);
	if (UStaticMeshComponent* Piece = Hang(Mesh, bAway ? Rides : Hand, bAway ? FTransform(FQuat::Identity, FVector(0.0, Place == TEXT("Back") ? -Inner : 0.0, Place == TEXT("Back") ? -(Bounds.Min.Z + Bounds.Max.Z) * (bRelic ? 0.33 : 0.5) - (Is({ TEXT("ga"), TEXT("gm"), TEXT("ax"), TEXT("mc"), TEXT("wh") }) ? 9.0 : 0.0)
			// Head at the belt, haft down the thigh.
			: Place == TEXT("Loop") ? 18.0 - Bounds.Max.Z * (bRelic ? 0.66 : 1.0) : 0.0), FVector(bRelic ? 0.66 : 1.0)) : InHand))
	{
		WeaponPieces.Add(Piece);
		Bow = bBow ? Piece : nullptr;
	}
	// The scabbard stays on the body whether the blade is in it or not.
	if (bSword)
	{
		HangScabbard(TEXT("sw"), Place, Bounds.Max.Z * (bRelic ? 0.66f : 1.f) + 2.f);
	}
	else if (bDagger)
	{
		HangScabbard(TEXT("dg"), Place, Bounds.Max.Z * (bRelic ? 0.66f : 1.f) + 1.5f);
	}
	else if (bGreat)
	{
		HangScabbard(TEXT("gs"), Place, Bounds.Max.Z * (bRelic ? 0.66f : 1.f) + 2.f);
	}
	if (Bow)
	{
		for (int32 Half = 0; Half < 2; ++Half)
		{
			UStaticMeshComponent* String = Hang(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), Bow, FTransform::Identity);
			String->SetCastShadow(false);
			AshenCombat::Tint(String, FLinearColor(0.6f, 0.55f, 0.42f));
			Strings.Add(String);
		}
		if (UStaticMeshComponent* Arrow = Hang(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), Bow, FTransform::Identity))
		{
			AshenCombat::Tint(Arrow, FLinearColor(0.32f, 0.2f, 0.09f));
			Arrow->SetVisibility(false);
			Strings.Add(Arrow);
		}
	}

	if (bTwin)
	{
		const FShape* Other_ = Off->Second ? ShapeOf(Off->Base) : nullptr;
		const FString Blade = Other_ ? FString(Other_->File) : FString(TEXT("dg"));
		const bool bShort = Blade == TEXT("dg") || Blade == TEXT("sl") || Blade == TEXT("sv"), bLong = Blade == TEXT("sw") || Blade == TEXT("ss") || Blade == TEXT("hb");
		UStaticMesh* Second = AshenModels::Pack(TEXT("Weapons"), *FString::Printf(TEXT("%s%d"), *Blade, StyleOf(*Off, Other_ ? Other_->Styles : 10)));
		// Beside a sword already there, the second goes through the belt on the other side.
		USceneComponent* Other = HeroBody ? HeroBody->Carry(bSword ? TEXT("HipBack") : TEXT("Hip")) : nullptr;
		if (UStaticMeshComponent* Piece = Hang(Second, bAway ? Other : HeroBody ? HeroBody->Grip(Left) : nullptr, bAway ? FTransform::Identity : FTransform(FVector(0.f, 0.f, 6.5f))))
		{
			WeaponPieces.Add(Piece);
			if (bSword && (bShort || bLong))
			{
				HangScabbard(bLong ? TEXT("sw") : TEXT("dg"), TEXT("HipBack"), Second->GetBoundingBox().Max.Z + 1.5f);
			}
			else if (!bSword && (bShort || bLong))
			{
				HangScabbard(bLong ? TEXT("sw") : TEXT("dg"), TEXT("Hip"), Second->GetBoundingBox().Max.Z + 1.5f);
			}
		}
	}
	else if (Off && Off->Base.Contains(TEXT("Quiver")))
	{
		if (UStaticMeshComponent* Quiver = Hang(AshenModels::Pack(TEXT("Basic"), TEXT("quiver")), HeroBody ? HeroBody->Carry(TEXT("Quiver")) : nullptr, FTransform(FQuat::Identity, FVector(0.f, 0.f, -6.f), FVector(1.12f))))
		{
			Carried.Add(Quiver);
		}
	}
	else if (Off && Off->Base.Contains(TEXT("Trap")))
	{
		if (UStaticMeshComponent* Traps = Hang(AshenModels::Pack(TEXT("Basic"), TEXT("traps")), HeroBody ? HeroBody->Carry(TEXT("Loop")) : nullptr, FTransform(FVector(0.f, 0.f, 8.f))))
		{
			Carried.Add(Traps);
		}
	}
	else if (Off && !bShieldEquipped)
	{
		// Orbs and books sit in the free hand, or hang at the belt.
		const FString& Name = Off->Base;
		const TCHAR* Thing = Name.Contains(TEXT("Grimoire")) ? TEXT("gm_tome") : Name.Contains(TEXT("Skull")) ? TEXT("ob_skull") : Name.Contains(TEXT("Spirit")) || Name.Contains(TEXT("Charm")) ? TEXT("ob_nature")
			: Name.Contains(TEXT("Crystal")) ? TEXT("ob_crystal") : TEXT("ob_arcane");
		USceneComponent* From = HeroBody ? (bAway ? HeroBody->Carry(TEXT("HipBack")) : HeroBody->Grip(Left)) : nullptr;
		if (UStaticMeshComponent* Piece = Hang(AshenModels::Pack(TEXT("Items"), Thing), From, bAway ? FTransform(FRotator(180.f, 0.f, 0.f), FVector(0.f, 0.f, 14.f), FVector(0.75f)) : FTransform::Identity))
		{
			WeaponPieces.Add(Piece);
		}
	}
	if (bShieldEquipped && Off)
	{
		struct FFace { const TCHAR* Word; const TCHAR* Shield; float Size; };
		static const FFace Faces[] = { { TEXT("Buckler"), TEXT("sh_buckler"), 1.5f }, { TEXT("Kite"), TEXT("sh_kite"), 1.5f }, { TEXT("Tower"), TEXT("sh_tower"), 1.45f }, { TEXT("Heater"), TEXT("sh_heater"), 1.5f },
			{ TEXT("Targe"), TEXT("sh_targe"), 1.55f }, { TEXT("Pavise"), TEXT("sh_pavise"), 1.4f }, { TEXT("Spiked"), TEXT("sh_spiked"), 1.5f }, { TEXT("Aegis"), TEXT("sh_aegis"), 1.5f },
			{ TEXT("Holy"), TEXT("sh_holy"), 1.5f }, { TEXT("Winged"), TEXT("sh_wing"), 1.5f } };
		const TCHAR* Shield_ = TEXT("sh_round");
		float Size = 1.6f;
		for (const FFace& Face : Faces)
		{
			if (Off->Base.Contains(Face.Word))
			{
				Shield_ = Face.Shield;
				Size = Face.Size;
				break;
			}
		}
		UStaticMesh* Face = AshenModels::Pack(TEXT("Shields"), Shield_);
		if (UStaticMesh* Own = RelicOf(Off))
		{
			Face = Own;
			Size = 0.85f;
		}
		Face = Face ? Face : AshenModels::Pack(TEXT("Shields"), TEXT("sh_round"));
		// The model's face is along +Y: across the grip's Z axis in hand, and outward on the back, clear of what else rides there.
		USceneComponent* From = HeroBody ? (bAway ? HeroBody->Carry(TEXT("Shield")) : HeroBody->Grip(Left)) : nullptr;
		const FVector Middle = Face ? Face->GetBoundingBox().GetCenter() * Size : FVector::ZeroVector;
		const FQuat Lie = FRotator(0.f, 0.f, -90.f).Quaternion() * FRotator(-90.f, 0.f, 0.f).Quaternion();
		if (UStaticMeshComponent* Piece = Hang(Face, From, bAway ? FTransform(FQuat::Identity, FVector(-Middle.X, (bOnBack ? Place == TEXT("Back") ? Inner + Outer + 0.2 : 4.6 : 0.3) - (Face ? Face->GetBoundingBox().Min.Y * Size : 0.0), -Middle.Z), FVector(Size)) : FTransform(Lie, FVector(0.f, 0.f, -3.f) + Lie.RotateVector(FVector::YAxisVector) * (RelicOf(Off) ? 7.0 : 0.0), FVector(Size))))
		{
			// Turned a quarter about its face, so that a tall one stands tall.
			ShieldPieces.Add(Piece);
		}
	}

	// An element bound into the weapon glows along its edge.
	if (Item && !Item->Enchant.IsNone() && WeaponPieces.Num() && !bAway)
	{
		const FAshenLook Look = FAshenLook::Of(Item->Enchant);
		if (UStaticMeshComponent* Edge = Hang(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), WeaponPieces[0],
			FTransform(FQuat::Identity, FVector(0.0, 0.0, Bounds.Max.Z * 0.55), FVector(0.012, 0.012, Bounds.Max.Z * 0.0085))))
		{
			Edge->SetCastShadow(false);
			AshenCombat::Tint(Edge, Look.Main * 9.f);
			WeaponPieces.Add(Edge);
		}
	}
	PlaceString();
}

void UAshenKitComponent::PlaceString()
{
	if (!Bow || Strings.Num() < 2 || !Bow->GetStaticMesh())
	{
		return;
	}
	const FBox Bounds = Bow->GetStaticMesh()->GetBoundingBox();
	const FTransform Frame = Bow->GetComponentTransform();
	const FVector Top = Frame.TransformPosition(FVector(0.0, Bounds.Max.Y - 1.0, Bounds.Max.Z - 1.5)), Foot = Frame.TransformPosition(FVector(0.0, Bounds.Max.Y - 1.0, Bounds.Min.Z + 1.5));
	FVector Nock = (Top + Foot) / 2.0;
	const bool bDrawn = !bAway && SwingStep != INDEX_NONE && SwingTime > 0.13f && SwingTime < 0.3f && HeroBody;
	if (bDrawn)
	{
		Nock = HeroBody->Grip(TEXT("HandGrip_R"))->GetComponentLocation();
		// The hand cannot be ahead of the string's rest.
		const FVector Back = Frame.TransformVectorNoScale(FVector::YAxisVector);
		const double Pulled = FMath::Max(FVector::DotProduct(Nock - (Top + Foot) / 2.0, Back), 0.0);
		Nock = (Top + Foot) / 2.0 + Back * Pulled;
	}
	auto Lay = [](UStaticMeshComponent* Piece, const FVector& A, const FVector& B, float Thick)
	{
		const FVector Way = B - A;
		Piece->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Way.GetSafeNormal()).ToQuat(), (A + B) / 2.0, FVector(Thick, Thick, Way.Size() / 100.0)));
	};
	Lay(Strings[0], Top, Nock, 0.006f);
	Lay(Strings[1], Foot, Nock, 0.006f);
	if (Strings.IsValidIndex(2))
	{
		Strings[2]->SetVisibility(bDrawn && !bBare);
		if (bDrawn)
		{
			Lay(Strings[2], Nock, Nock - Frame.TransformVectorNoScale(FVector::YAxisVector) * 72.0, 0.012f);
		}
	}
}

void UAshenKitComponent::ToggleSheath()
{
	if (!AshenCombat::IsAlive(GetOwner()) || SwingStep != INDEX_NONE || bBlocking)
	{
		return;
	}
	const bool bTo = !(Stowing >= 0.f ? bStowTo : bAway);
	SheathWish = bTo ? -1 : 1;
	Quiet = 0.f;
	Stow(bTo);
	Say(bTo ? TEXT("Weapon sheathed") : TEXT("Weapon drawn"));
}

void UAshenKitComponent::Stow(bool bPutAway)
{
	if (Stowing >= 0.f)
	{
		bStowTo = bPutAway;
		return;
	}
	if (bAway != bPutAway)
	{
		bStowTo = bPutAway;
		Stowing = 0.f;
	}
}

void UAshenKitComponent::DrawNow()
{
	Stowing = -1.f;
	bStrikeWhenDrawn = false;
	Quiet = 0.f;
	if (bAway)
	{
		bAway = false;
		AshenVoice::Play(this, TEXT("unsheathe"), 0.55f);
		DressArms();
	}
}

void UAshenKitComponent::MindSheath(float DeltaTime)
{
	const AActor* Hero = GetOwner();
	Quiet += DeltaTime;
	if (SwingStep != INDEX_NONE || bBlocking)
	{
		Quiet = 0.f;
	}
	const bool bThreat = AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 1300.f).ContainsByPredicate([Hero](const ACharacter* Enemy)
	{
		// Only what can be seen, or has seen the hero.
		FHitResult Hit;
		return !Hero->GetWorld()->LineTraceSingleByObjectType(Hit, Hero->GetActorLocation(), Enemy->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic));
	});
	if (bThreat)
	{
		Quiet = 0.f;
		if (SheathWish != -1 && bAway && Stowing < 0.f)
		{
			Stow(false);
		}
	}
	else if (SheathWish != 1 && !bAway && Stowing < 0.f && Quiet > 4.f)
	{
		SheathWish = 0;
		Stow(true);
	}
	if (Stowing >= 0.f)
	{
		const float Before = Stowing;
		Stowing += DeltaTime * (bStrikeWhenDrawn ? 2.4f : 1.f);
		if (Before < AshenMoves::StowTime * 0.5f && Stowing >= AshenMoves::StowTime * 0.5f && bAway != bStowTo)
		{
			bAway = bStowTo;
			AshenVoice::Play(this, bAway ? TEXT("sheathe") : TEXT("unsheathe"), 0.55f);
			DressArms();
		}
		if (Stowing >= AshenMoves::StowTime)
		{
			Stowing = -1.f;
			if (bAway != bStowTo)
			{
				bAway = bStowTo;
				DressArms();
			}
			if (bStrikeWhenDrawn && !bAway)
			{
				bStrikeWhenDrawn = false;
				Attack();
			}
		}
	}
}

// ---- the rhythm of a fight

FString UAshenKitComponent::GaugeName(FName Path)
{
	const FSwing* Finish = FinisherOf(Path, FString());
	return Finish ? FString(Finish->Gauge) : FString(TEXT("Focus"));
}

void UAshenKitComponent::FillGauge(float Amount)
{
	if (UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()))
	{
		return;
	}
	const bool bWas = Gauge >= 100.f;
	Gauge = FMath::Clamp(Gauge + Amount, 0.f, 100.f);
	if (!bWas && Gauge >= 100.f)
	{
		const UAshenGame* Game = UAshenGame::Get(this);
		const FSwing* Finish = Game ? FinisherOf(const_cast<UAshenGame*>(Game)->Hero().Path, FString()) : nullptr;
		Say(FString::Printf(TEXT("%s is full: your next skill brings %s"), Finish ? Finish->Gauge : TEXT("Focus"), Finish ? Finish->Name : TEXT("a finisher")));
	}
}

void UAshenKitComponent::Tally(float Amount, AActor* Enemy)
{
	Dealt.Add(FVector2f(0.f, Amount));
	if (Enemy)
	{
		FAshenMeter::Of().Hit(Enemy->GetActorLocation() + FVector(0.f, 0.f, Enemy->GetSimpleCollisionHalfHeight() * 0.8f), Amount, GetWorld()->GetTimeSeconds());
		const bool bLast = Amount >= AshenCombat::GetNumber(Enemy, TEXT("Current HP"));
		const UAshenMonsterComponent* Who = Enemy->FindComponentByClass<UAshenMonsterComponent>();
		const FAshenThroat& Throat = FAshenThroat::Of(Who ? Who->Race : FName());
		const FVector At = Enemy->GetActorLocation();
		AshenVoice::PlayAt(this, Amount > Held().Damage * 2.4f ? FString(TEXT("crit")) : FString(Throat.Struck), At, 0.75f);
		if (bLast)
		{
			AshenVoice::PlayAt(this, FString(TEXT("v_")) + Throat.Voice + TEXT("_die"), At, 0.8f * Throat.Loud);
			AshenVoice::PlayAt(this, TEXT("fall"), At, 0.4f);
		}
		else if (FMath::FRand() < 0.4f)
		{
			AshenVoice::PlayAt(this, FString(TEXT("v_")) + Throat.Voice + TEXT("_hurt"), At, 0.55f * Throat.Loud);
		}
	}
	LastFoe = Enemy;
	FoeFor = 4.f;
	Quiet = 0.f;
}

void UAshenKitComponent::Finisher()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	const FAshenPathRow Way = Game ? Game->Path() : FAshenPathRow();
	const FSwing* Finish = Game ? FinisherOf(Game->Hero().Path, Way.DisplayName) : nullptr;
	if (!Hero || !Finish)
	{
		return;
	}
	const FVector Centre = Finish->bAt ? AimPoint(1400.f) : Hero->GetActorLocation();
	const float Reach = Finish->Radius * 4.2f;
	const FString Element = Way.Elements.Num() ? Way.Elements[0] : FString(TEXT("Arcane"));
	const FAshenLook Look = FAshenLook::Of(*Element);
	Flash(Centre, Reach, Element);
	AAshenSparks::Play(GetWorld(), Centre, Finish->bAt ? EAshenSpell::Strike : EAshenSpell::ShotBurst, Reach * 0.5f, 0.f, nullptr, &Look);
	const float Blow = Held().Damage * 1.4f * Finish->Damage;
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Centre, Reach))
	{
		const float Hit = WithGear(Blow) * FMath::FRandRange(0.9f, 1.1f);
		{
			FAshenCause By(Finish->Name, FName(*Element));
			AshenCombat::Damage(Enemy, Hit, Hero);
		}
		Landed(Enemy, Hit);
		if (UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>())
		{
			Monster->Stun = FMath::Max(Monster->Stun, Finish->Stun);
			Monster->Slow = FMath::Max(Monster->Slow, Finish->Slow);
			if (Finish->Rot > 0.f)
			{
				Monster->Burn = Finish->Rot;
				Monster->BurnPerSecond = Hit * 0.3f;
			}
		}
		if (Finish->Knock != 0.f && AshenCombat::IsAlive(Enemy))
		{
			AshenCombat::Shove(Enemy, (Enemy->GetActorLocation() - Centre) * (Finish->Knock > 0.f ? 1.f : -1.f), 880.f);
		}
	}
	Heal(AshenCombat::GetNumber(Hero, TEXT("Max HP")) * Finish->Mend);
	AshenVoice::Play(this, TEXT("master"));
	Tell(FString(Finish->Name) + TEXT("!"), 2.f);
}

void UAshenKitComponent::Landed(ACharacter* Enemy, float Hit)
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !Enemy)
	{
		return;
	}
	Quiet = 0.f;
	if (FMath::FRand() < 0.04f)
	{
		Game->Wear(true);
	}
	const FAshenTotals Gear = Game->Totals();
	auto Chance = [&Gear](const TCHAR* Which) { return FMath::FRand() * 100.f < Gear.Effects.FindRef(Which); };
	if (const float Steal = Gear.Effects.FindRef(TEXT("ls")); Steal > 0.f)
	{
		Heal(Hit * Steal / 100.f);
	}
	if (!AshenCombat::IsAlive(Enemy) && Gear.ManaPerKill > 0.f)
	{
		const double Most = AshenCombat::GetNumber(GetOwner(), TEXT("MaxMana"));
		AshenCombat::SetNumber(GetOwner(), TEXT("CurrentMana"), FMath::Min(AshenCombat::GetNumber(GetOwner(), TEXT("CurrentMana")) + Most * Gear.ManaPerKill / 100.0, Most));
	}
	UAshenMonsterComponent* Monster = Enemy->FindComponentByClass<UAshenMonsterComponent>();
	if (!Monster || !AshenCombat::IsAlive(Enemy))
	{
		return;
	}
	if (const float Holy = Gear.Effects.FindRef(TEXT("holy")); Holy > 0.f && (Monster->Race == TEXT("skeleton") || Monster->Race == TEXT("wraith")))
	{
		FAshenCause By(TEXT("Holy light"), TEXT("Holy"));
		AshenCombat::Damage(Enemy, Hit * Holy / 100.f, GetOwner());
	}
	auto Eat = [Monster](float Seconds, float PerSecond)
	{
		Monster->Burn = FMath::Max(Monster->Burn, Seconds);
		Monster->BurnPerSecond = FMath::Max(Monster->BurnPerSecond, PerSecond);
	};
	auto Show = [this, Enemy](const TCHAR* Element)
	{
		Burst(Enemy->GetActorLocation(), Element);
	};
	if (Chance(TEXT("burn"))) { Eat(3.f, Hit * 0.25f); Show(TEXT("Fire")); }
	if (Chance(TEXT("pois"))) { Eat(5.f, Hit * 0.16f); Show(TEXT("Nature")); }
	if (Chance(TEXT("bleed"))) { Eat(4.f, Hit * 0.2f); }
	if (Chance(TEXT("chill"))) { Monster->Slow = FMath::Max(Monster->Slow, 2.5f); Show(TEXT("Ice")); }
	if (Chance(TEXT("shock")))
	{
		Monster->Stun = FMath::Max(Monster->Stun, 0.5f);
		FAshenCause By(TEXT("Shock"), TEXT("Lightning"));
		AshenCombat::Damage(Enemy, Hit * 0.4f, GetOwner());
		Show(TEXT("Lightning"));
	}
}

// ---- supplies, the way home, and what the floors hold

AAshenFloor* UAshenKitComponent::Floor() const
{
	if (!FloorSeen.IsValid())
	{
		FloorSeen = Cast<AAshenFloor>(UGameplayStatics::GetActorOfClass(this, AAshenFloor::StaticClass()));
	}
	return FloorSeen.Get();
}

void UAshenKitComponent::ReturnToTown()
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !AshenCombat::IsAlive(GetOwner()) || UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()) || Reading >= 0.f)
	{
		return;
	}
	if (Game->Hero().Potions.FindRef(TEXT("rs")) <= 0)
	{
		Tell(TEXT("No Return Scroll in your belt. The gate you came in by also leads home."), 4.f);
		return;
	}
	Reading = 0.f;
	ReadHP = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP"));
	Tell(TEXT("Reading the Return Scroll... hold still"), 2.5f);
}

void UAshenKitComponent::TakeSupplies(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Game)
	{
		return;
	}
	const TArray<FName> Taken = Game->Used;
	Game->Used.Reset();
	for (const FName& Each : Taken)
	{
		const double Most = AshenCombat::GetNumber(Hero, TEXT("Max HP")), Mana = AshenCombat::GetNumber(Hero, TEXT("MaxMana"));
		if (Each == TEXT("sp")) Buffs.Add(TEXT("spd"), FVector2f(20.f, 20.f));
		else if (Each == TEXT("ar")) Buffs.Add(TEXT("arm"), FVector2f(18.f, 20.f));
		else if (Each == TEXT("fu")) Buffs.Add(TEXT("dmg"), FVector2f(20.f, 20.f));
		else if (Each == TEXT("rg")) { RegenPerSecond = Most * 0.05; RegenLeft = 10.f; }
		else if (Each == TEXT("rest"))
		{
			RefreshHero(true);
		}
		else if (Each == TEXT("rs"))
		{
			// Given back, and read the proper way.
			++Game->Hero().Potions.FindOrAdd(TEXT("rs"));
			ReturnToTown();
		}
		else if (Each.ToString().StartsWith(TEXT("hp")) || Each.ToString().StartsWith(TEXT("mp")))
		{
			const bool bMana = Each.ToString().StartsWith(TEXT("mp"));
			const FString Grade = Each.ToString().Mid(2);
			const float Share = Grade == TEXT("0") ? (bMana ? 0.3f : 0.22f) : Grade == TEXT("2") ? (bMana ? 0.85f : 0.6f) : Grade == TEXT("3") ? 1.f : bMana ? 0.6f : 0.4f;
			const TCHAR* Pool = bMana ? TEXT("CurrentMana") : TEXT("Current HP");
			AshenCombat::SetNumber(Hero, Pool, FMath::Min(AshenCombat::GetNumber(Hero, Pool) + (bMana ? Mana : Most) * Share, bMana ? Mana : Most));
		}
	}
	if (Reading >= 0.f)
	{
		const double Now = AshenCombat::GetNumber(Hero, TEXT("Current HP"));
		if (Now < ReadHP - 0.05 || Hero->GetVelocity().Size2D() > 120.f)
		{
			Reading = -1.f;
			Tell(TEXT("The reading was broken!"), 2.f);
			return;
		}
		ReadHP = Now;
		Reading += DeltaTime;
		if (FMath::FRand() < DeltaTime * 8.f)
		{
			const FAshenLook Look = FAshenLook::Of(TEXT("Ice"));
			AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Rise, 90.f, 0.5f, nullptr, &Look);
		}
		if (Reading >= 2.5f)
		{
			Reading = -1.f;
			int32& Left = Game->Hero().Potions.FindOrAdd(TEXT("rs"));
			Left = FMath::Max(0, Left - 1);
			Game->Save();
			UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true);
		}
	}
}

void UAshenKitComponent::GatherTick(float DeltaTime)
{
	AAshenFloor* Below = Gathering >= 0.f ? Floor() : nullptr;
	if (!Below)
	{
		Gathering = -1.f;
		return;
	}
	if (GetOwner()->GetVelocity().Size2D() > 120.f || SwingStep != INDEX_NONE || bBlocking)
	{
		Gathering = -1.f;
		Working_ = INDEX_NONE;
		PutToolBy();
		return;
	}
	UAshenGame* Mine = UAshenGame::Get(this);
	static const TCHAR* Trades[] = { TEXT("Mining"), TEXT("Logging"), TEXT("Herbalism") };
	const bool bTrade = Working_ >= 0 && Working_ <= 2 && Mine;
	// A practised hand is quicker.
	Gathering += DeltaTime * (bTrade ? 1.f + 0.03f * (Mine->TradeLevel(Trades[Working_]) - 1) : 1.f);
	if (Below->Gathered(Gathering) >= 1.f)
	{
		Gathering = -1.f;
		FString Got = Below->Reap();
		if (bTrade)
		{
			if (FMath::FRand() < 0.03f * Mine->TradeLevel(Trades[Working_]))
			{
				Mine->Gain(WorkGives, 1);
				Got += TEXT(", and one more for a practised hand");
			}
			Got += Mine->Practise(Trades[Working_], 3 + 3 * WorkRank);
		}
		Working_ = INDEX_NONE;
		PutToolBy();
		Tell(Got, 4.f);
	}
}
