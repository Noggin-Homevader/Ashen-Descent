#include "AshenMonster.h"
#include "AshenFloor.h"
#include "AshenKin.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "AshenMeter.h"

#include "AshenBossComponent.h"

#include "AshenBatBody.h"
#include "AshenCombat.h"
#include "AshenData.h"
#include "AshenKitComponent.h"
#include "AshenModels.h"
#include "AshenOmen.h"
#include "AshenSigil.h"
#include "AshenRanks.h"
#include "AshenVoice.h"
#include "AshenMonsterBody.h"
#include "AshenSkillActors.h"
#include "AshenSparks.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "BrainComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

FAshenMonsterArms AshenArmsFor(FName Race, FName Role, int32 Floor)
{
	FAshenMonsterArms Arms;
	static const TSet<FName> Handed = { TEXT("goblin"), TEXT("skeleton"), TEXT("orc"), TEXT("wraith"), TEXT("cultist"), TEXT("minotaur"), TEXT("imp"), TEXT("gobtaur") };
	if (!Handed.Contains(Race))
	{
		return Arms;
	}
	struct FKind { const TCHAR* Word; const TCHAR* File; int32 Styles; float Damage; const TCHAR* Title; };
	static const FKind Kinds[] = { { TEXT("sword"), TEXT("sw"), 14, 1.f, TEXT("Swordsman") }, { TEXT("axe"), TEXT("ax"), 7, 1.2f, TEXT("Axeman") }, { TEXT("spear"), TEXT("sp"), 8, 0.95f, TEXT("Spearman") }, { TEXT("mace"), TEXT("mc"), 8, 1.25f, TEXT("Mace Bearer") },
		{ TEXT("scythe"), TEXT("sc"), 7, 1.35f, TEXT("Reaper") }, { TEXT("dagger"), TEXT("dg"), 10, 0.8f, TEXT("Cutthroat") }, { TEXT("greatsword"), TEXT("gs"), 8, 1.4f, TEXT("Greatsword Knight") }, { TEXT("greataxe"), TEXT("ga"), 3, 1.4f, TEXT("Crusher") },
		{ TEXT("shortbow"), TEXT("sb"), 4, 0.85f, TEXT("Archer") }, { TEXT("longbow"), TEXT("lb"), 5, 1.f, TEXT("Longbow Sniper") }, { TEXT("crossbow"), TEXT("xb"), 3, 1.3f, TEXT("Crossbowman") }, { TEXT("staff"), TEXT("st"), 14, 1.f, TEXT("Mage") }, { TEXT("wand"), TEXT("wd"), 4, 0.85f, TEXT("Hexer") } };
	auto Pick = [](std::initializer_list<const TCHAR*> Words) { return *(Words.begin() + FMath::RandHelper(Words.size())); };
	const TCHAR* Word = Race == TEXT("minotaur") ? Pick({ TEXT("greataxe"), TEXT("greatsword") }) : Race == TEXT("imp") ? TEXT("wand") : Race == TEXT("gobtaur") ? TEXT("spear")
		: Role == TEXT("brute") ? (Race == TEXT("skeleton") ? Pick({ TEXT("greatsword"), TEXT("mace"), TEXT("scythe"), TEXT("axe") }) : Pick({ TEXT("greatsword"), TEXT("mace"), TEXT("greataxe") }))
		: Role == TEXT("archer") ? Pick({ TEXT("shortbow"), TEXT("longbow"), TEXT("crossbow") }) : Role == TEXT("mage") || Role == TEXT("cleric") ? Pick({ TEXT("staff"), TEXT("staff"), TEXT("wand") })
		: Race == TEXT("skeleton") ? Pick({ TEXT("sword"), TEXT("sword"), TEXT("axe"), TEXT("spear"), TEXT("spear"), TEXT("mace"), TEXT("dagger"), TEXT("scythe") }) : Pick({ TEXT("sword"), TEXT("axe"), TEXT("spear") });
	for (const FKind& Each : Kinds)
	{
		if (FCString::Strcmp(Word, Each.Word) == 0)
		{
			// Rough gear on the upper floors, stranger styles further down.
			Arms.Mesh = FString::Printf(TEXT("%s%d"), Each.File, FMath::RandHelper(FMath::Clamp(1 + Floor / 2, 1, Each.Styles)));
			Arms.Damage = Each.Damage;
			Arms.Title = Role == TEXT("cleric") ? FString(TEXT("Priest")) : FString(Each.Title);
		}
	}
	const FString Kind = Arms.Mesh.Left(2);
	Arms.bLeftHand = Kind == TEXT("sb") || Kind == TEXT("lb");
	Arms.bShootsArrows = Arms.bLeftHand || Kind == TEXT("xb");
	Arms.bUpright = Kind == TEXT("st") || Kind == TEXT("sc") || Arms.bLeftHand;
	Arms.bShield = Role == TEXT("grunt") && (Kind == TEXT("sw") || Kind == TEXT("ax") || Kind == TEXT("mc")) && FMath::FRand() < 0.4f;
	return Arms;
}

UAshenMonsterComponent::UAshenMonsterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UAshenMonsterComponent::Dress(const FColor& Colour)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	if (!Monster)
	{
		return;
	}
	const FAshenRaceRow Kind = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Race);
	const float Feet = -Monster->GetSimpleCollisionHalfHeight() / Monster->GetActorScale3D().Z;
	const float Scale = 1.f / FMath::Max(Kind.Size, 0.1f);
	// The models move on skeletons of their own. The bat works its wings out as it flies; the rest play the web game's
	// recorded movement. A model with neither stands rigid.
	if (Race == TEXT("bat"))
	{
		UAshenBatBody* Bat = NewObject<UAshenBatBody>(Monster);
		Bat->RegisterComponent();
		if (USceneComponent* Worn = Bat->Wear(Monster->GetRootComponent(), Feet, Scale))
		{
			Coat(Worn);
			Model.Add(Worn);
			bToppled = true;
		}
	}
	else if (Race == TEXT("slime"))
	{
		// Swamp green, bile, amber and tar, by place.
		const FName Gels[] = { TEXT("4AC86A"), TEXT("B4C23A"), TEXT("E0962A"), TEXT("4A4A58") };
		const int32 Lot = FMath::RandHelper(5);
		const int32 Gel = Homeland == TEXT("swamp") ? Lot % 2 : Homeland == TEXT("dunes") ? 1 + Lot % 2 : Homeland == TEXT("snow") ? (Lot % 2) * 3 : Lot < 2 ? 0 : Lot == 2 ? 1 : Lot == 3 ? 3 : 2;
		Congeal(Kin ? Kin->Glow().ToFColor(true) : FColor::FromHex(Gels[Gel].ToString()), Feet, Scale * (bLeads ? 1.f : 1.15f));
	}
	else if (const TCHAR* File = Kin && Kin->Model ? Kin->Model : AshenModels::ForRace(Race))
	{
		UAshenMonsterBody* Made = NewObject<UAshenMonsterBody>(Monster);
		Made->RegisterComponent();
		if (USceneComponent* Worn = Made->Wear(Monster->GetRootComponent(), File, Feet, Scale))
		{
			Body = Made;
			Coat(Worn);
			if (Kin && !Kin->Model)
			{
				Made->Steep(Kin->Dye());
			}
			Made->Arm(Arms.Mesh, Arms.bLeftHand, Arms.bUpright, Arms.bShield);
			// Trophies and finery go to those who lead; brutes have some of it, and most have none.
			Made->Deck(bLeads || Monster->FindComponentByClass<UAshenBossComponent>() ? 2 : Role == TEXT("brute") ? 1 : 0);
			Made->bTrails = true;
			Model.Add(Worn);
			bToppled = true;
		}
		else
		{
			Made->DestroyComponent();
		}
	}
	if (Model.IsEmpty())
	{
		Model = AshenModels::Wear(Monster->GetRootComponent(), AshenModels::ForRace(Race), Feet, Scale);
	}
	if (!Model.IsEmpty())
	{
		// The game's own model takes the place of the stand-in.
		Monster->GetMesh()->SetVisibility(false, false);
		TInlineComponentArray<UStaticMeshComponent*> Bones(Monster);
		for (UStaticMeshComponent* Bone : Bones)
		{
			// What the model itself holds stays.
			if (!Model.ContainsByPredicate([Bone](const auto& Worn) { return Worn == Bone || Bone->IsAttachedTo(Worn); }))
			{
				Bone->SetVisibility(false, false);
			}
		}
	}
	else
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenTint.M_AshenTint")))
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(Colour));
			for (int32 Slot = 0; Slot < Monster->GetMesh()->GetNumMaterials(); ++Slot)
			{
				Monster->GetMesh()->SetMaterial(Slot, Material);
			}
			// The skeletons are put together from separate bones; the dark pieces stay dark.
			TInlineComponentArray<UStaticMeshComponent*> Bones(Monster);
			for (UStaticMeshComponent* Bone : Bones)
			{
				const UMaterialInterface* Now = Bone->GetMaterial(0);
				if (!Now || !Now->GetName().Contains(TEXT("Dark")))
				{
					Bone->SetMaterial(0, Material);
				}
			}
		}

	}

	if (Body)
	{
		Hull = Body->Frame();
	}
	else if (Lump)
	{
		Hull = FBox(FVector(-56.0, -56.0, 0.0), FVector(56.0, 56.0, 78.0)).TransformBy(Lump->GetRelativeTransform());
	}
	else if (Race == TEXT("bat"))
	{
		Hull = FBox(FVector(-26.0, -44.0, -18.0), FVector(26.0, 44.0, 62.0));
	}
	if (Hull.IsValid)
	{
		// Never thinner than a sword can find, nor all the way down through the floor.
		const FVector Least(26.0, 24.0, 30.0), Mid = Hull.GetCenter(), Half = Hull.GetExtent().ComponentMax(Least);
		Hull = FBox(Mid - Half, Mid + Half);
		// Its own blows go as far as its body does.
		const float Size = Monster->GetActorScale3D().X, Front = static_cast<float>(Hull.Max.X) * Size;
		if (Front > 75.f)
		{
			AshenCombat::SetNumber(Monster, TEXT("Melee Trace Distance"), FMath::Max(AshenCombat::GetNumber(Monster, TEXT("Melee Trace Distance"), 75.0), Front + 55.0));
			AshenCombat::SetNumber(Monster, TEXT("Melee Trace Radius"), FMath::Max(AshenCombat::GetNumber(Monster, TEXT("Melee Trace Radius"), 50.0), FMath::Min(Hull.GetExtent().Y * Size * 0.8, 130.0)));
		}
	}

	Label = NewObject<UTextRenderComponent>(Monster);
	Label->SetupAttachment(Monster->GetRootComponent());
	Label->SetUsingAbsoluteRotation(true);
	Label->SetUsingAbsoluteScale(true);
	Label->RegisterComponent();
	Label->SetRelativeLocation(FVector(0.f, 0.f, Monster->GetSimpleCollisionHalfHeight() / Monster->GetActorScale3D().Z + 45.f));
	Label->SetText(FText::FromString(DisplayName));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(16.f);
	Label->SetTextRenderColor(Level > 0 ? AshenRanks::Hue(RankNo).ToFColor(true) : Colour);
}

void UAshenMonsterComponent::Congeal(const FColor& Colour, float Feet, float Scale)
{
	AActor* Monster = GetOwner();
	Lump = NewObject<USceneComponent>(Monster);
	Lump->SetupAttachment(Monster->GetRootComponent());
	Lump->RegisterComponent();
	Lump->SetRelativeLocation(FVector(0.f, 0.f, Feet));
	Lump->SetRelativeScale3D(FVector(Scale));
	Model.Add(Lump);
	bToppled = true;
	Wobble = FMath::FRandRange(0.f, 6.f);
	auto Blob = [&](const FVector& At, const FVector& Size, const FLinearColor& Body_, const FLinearColor& Light, float Power)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Monster);
		Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetupAttachment(Lump);
		Piece->RegisterComponent();
		Piece->SetRelativeLocation(At);
		Piece->SetRelativeScale3D(Size / 100.0);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow")))
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Piece);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Body_);
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Light);
			Own->SetScalarParameterValue(TEXT("Power"), Power);
			Piece->SetMaterial(0, Own);
		}
		Model.Add(Piece);
	};
	const FLinearColor Gel(Colour);
	LumpHue = Gel;
	if (UStaticMesh* Whole = AshenGel::Piece(TEXT("sl_body")))
	{
		auto Part = [&](UStaticMesh* Mesh, UMaterialInterface* Paint, bool bShadow)
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Monster);
			Piece->SetStaticMesh(Mesh);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCanEverAffectNavigation(false);
			Piece->SetCastShadow(bShadow);
			Piece->SetupAttachment(Lump);
			Piece->RegisterComponent();
			Piece->SetMaterial(0, Paint);
			Model.Add(Piece);
			return Piece;
		};
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow"));
		auto Glowing = [&](const FLinearColor& Skin, const FLinearColor& Light, float Power)
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Monster);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Skin);
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Light);
			Own->SetScalarParameterValue(TEXT("Power"), Power);
			return Own;
		};
		UMaterialInstanceDynamic* Flesh = AshenGel::Paint(Monster, Gel);
		Part(Whole, Flesh, true);
		Part(AshenGel::Piece(TEXT("sl_core")), Glowing(Gel * 0.5f, FMath::Lerp(Gel, FLinearColor::White, 0.3f), 1.1f), false);
		Part(AshenGel::Piece(TEXT("sl_bones")), Glowing(FLinearColor(0.42f, 0.38f, 0.28f), FLinearColor(0.42f, 0.38f, 0.28f), 0.08f), false);
		Limb = Part(AshenGel::Piece(TEXT("sl_arm")), Flesh, false);
		Limb->SetRelativeLocation(FVector(22.f, FMath::RandBool() ? 26.f : -26.f, 34.f));
		Limb->SetVisibility(false);
		return;
	}
	Blob(FVector(0.f, 0.f, 34.f), FVector(118.f, 118.f, 84.f), Gel * 0.8f, Gel, 0.18f);
}

const FAshenThroat& FAshenThroat::Of(FName Race)
{
	static const FAshenThroat Plain = { TEXT("man"), TEXT("hit_flesh"), 1.f, 95.f, 1.f };
	static const TMap<FName, FAshenThroat> All = {
		{ TEXT("goblin"), { TEXT("small"), TEXT("hit_flesh"), 0.8f, 70.f, 0.6f } }, { TEXT("imp"), { TEXT("small"), TEXT("hit_flesh"), 0.85f, 65.f, 0.5f } },
		{ TEXT("skeleton"), { TEXT("bone"), TEXT("hit_bone"), 1.f, 90.f, 0.7f } }, { TEXT("orc"), { TEXT("big"), TEXT("hit_flesh"), 0.9f, 105.f, 1.5f } },
		{ TEXT("wraith"), { TEXT("ghost"), TEXT("hit_ghost"), 0.7f, 0.f, 0.f } }, { TEXT("wolf"), { TEXT("beast"), TEXT("hit_flesh"), 0.85f, 95.f, 0.6f } },
		{ TEXT("spider"), { TEXT("bug"), TEXT("hit_slime"), 0.6f, 60.f, 0.5f } }, { TEXT("bat"), { TEXT("bat"), TEXT("hit_flesh"), 0.35f, 0.f, 0.f } },
		{ TEXT("slime"), { TEXT("slime"), TEXT("hit_slime"), 0.8f, 0.f, 0.f } }, { TEXT("cultist"), { TEXT("man"), TEXT("hit_flesh"), 0.8f, 95.f, 0.9f } },
		{ TEXT("golem"), { TEXT("stone"), TEXT("hit_stone"), 1.f, 120.f, 2.6f } }, { TEXT("gobtaur"), { TEXT("beast"), TEXT("hit_flesh"), 0.9f, 110.f, 1.7f } },
		{ TEXT("dragon"), { TEXT("dragon"), TEXT("hit_stone"), 1.1f, 170.f, 3.f } }, { TEXT("hatchling"), { TEXT("beast"), TEXT("hit_flesh"), 0.7f, 80.f, 0.7f } },
		{ TEXT("bear"), { TEXT("big"), TEXT("hit_flesh"), 1.f, 120.f, 2.f } }, { TEXT("crab"), { TEXT("bug"), TEXT("hit_stone"), 0.7f, 75.f, 1.2f } },
		{ TEXT("minotaur"), { TEXT("big"), TEXT("hit_flesh"), 1.1f, 125.f, 2.3f } }, { TEXT("croc"), { TEXT("big"), TEXT("hit_flesh"), 0.9f, 110.f, 1.8f } },
		{ TEXT("raid"), { TEXT("dragon"), TEXT("hit_stone"), 1.1f, 0.f, 0.f } }, { TEXT("anchor"), { TEXT("stone"), TEXT("hit_stone"), 0.8f, 0.f, 0.f } }, { TEXT("sunspawn"), { TEXT("bug"), TEXT("hit_stone"), 0.7f, 80.f, 0.7f } } };
	const FAshenThroat* Found = All.Find(Race);
	return Found ? *Found : Plain;
}

void UAshenMonsterComponent::Strike()
{
	if (Body)
	{
		Body->Strike();
	}
	if (Limb && FeatLeft <= 0.f && FeatRush <= 0.f)
	{
		Lash = 0.62f;
	}
	const FAshenThroat& Throat = FAshenThroat::Of(Race);
	AshenVoice::PlayAt(this, Throat.Heavy > 1.4f ? TEXT("swing_heavy") : TEXT("swing_light"), GetOwner()->GetActorLocation(), 0.45f);
	if (FMath::FRand() < 0.35f)
	{
		AshenVoice::PlayAt(this, FString(TEXT("v_")) + Throat.Voice + TEXT("_call"), GetOwner()->GetActorLocation(), 0.5f * Throat.Loud);
	}
}

void UAshenMonsterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	// A model with no skeleton cannot play a death, so it topples.
	if (Monster && !bToppled && !Model.IsEmpty() && !AshenCombat::IsAlive(Monster))
	{
		bToppled = true;
		for (USceneComponent* Piece : Model)
		{
			Piece->AddRelativeRotation(FRotator(0.f, 0.f, 90.f));
		}
	}
	MindRank(DeltaTime);
	MindKin(DeltaTime);
	const bool bAlive = AshenCombat::IsAlive(Monster);
	if (Lump && Monster)
	{
		// It hops as it goes and quivers as it waits; dead, it runs out flat.
		const float Pace = FMath::Clamp(Monster->GetVelocity().Size2D() / 250.f, 0.f, 1.f);
		Wobble += DeltaTime * (2.4f + 5.f * Pace);
		const float Own = 1.f / FMath::Max(AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Race).Size, 0.1f);
		float Swell = bAlive ? 1.f + (0.05f + 0.14f * Pace) * FMath::Sin(Wobble) : FMath::FInterpTo(Lump->GetRelativeScale3D().Z / Own, 0.12f, DeltaTime, 5.f), Lean = 0.f;
		if (bAlive && Limb)
		{
			// A.D's slime: it drags itself along, gathers before it leaps, comes down flat, swells before it spits, and throws an arm of itself.
			Lean = Pace * (0.08f - 0.10f * FMath::Sin(Wobble));
			Lash = FMath::Max(0.f, Lash - DeltaTime);
			Flat = FMath::Max(0.f, Flat - DeltaTime);
			const bool bLeaps = Leaping();
			if (FeatRush > 0.f)
			{
				const float U = 1.f - FMath::Clamp(FeatRush / 0.42f, 0.f, 1.f);
				Swell = 1.38f - 0.5f * U * U;
				Lean = 0.35f * (U - 0.35f);
			}
			else if (FeatLeft > 0.f)
			{
				const float U = FMath::Clamp(1.f - FeatLeft / 0.7f, 0.f, 1.f);
				Swell = bLeaps ? 1.f - 0.46f * FMath::Sin(U * 1.57f) + 0.025f * U * FMath::Sin(Wobble * 14.f) : U < 0.8f ? 1.f + 0.34f * U : 0.8f;
				Lean = bLeaps ? -0.10f * U : U < 0.8f ? -0.3f * U : 0.4f;
			}
			else if (Flat > 0.f)
			{
				const float U = Flat / 0.5f;
				Swell *= 1.f - 0.52f * U * FMath::Cos((1.f - U) * 9.f);
			}
			const bool bThrown = Lash > 0.f && Flat <= 0.f;
			Limb->SetVisibility(bThrown);
			if (bThrown)
			{
				const float U = 1.f - Lash / 0.62f, Up = FMath::Clamp(U / 0.4f, 0.f, 1.f), Out = FMath::Clamp((U - 0.4f) / 0.22f, 0.f, 1.f), Back = FMath::Clamp((U - 0.75f) / 0.25f, 0.f, 1.f);
				Swell *= 1.f + 0.3f * Up * (1.f - Out) - 0.16f * Out * (1.f - Back);
				Lean += -0.34f * Up * (1.f - Out) + 0.42f * Out * (1.f - Back);
				Limb->SetRelativeRotation(FRotator(FMath::Lerp(78.f, -4.f, Out), 0.f, 0.f));
				Limb->SetRelativeScale3D(FVector(FMath::Max(0.05f, FMath::Lerp(0.7f * Up, 1.45f, Out) * (1.f - Back)), 1.2f - 0.3f * Out, 1.2f - 0.3f * Out));
			}
		}
		else if (Limb)
		{
			Limb->SetVisibility(false);
		}
		Lump->SetRelativeScale3D(FVector(1.f / FMath::Sqrt(FMath::Max(Swell, 0.3f)), 1.f / FMath::Sqrt(FMath::Max(Swell, 0.3f)), Swell) * Own);
		Lump->SetRelativeRotation(FRotator(-FMath::RadiansToDegrees(Lean) * 0.6f, 0.f, 0.f));
	}
	if (Label)
	{
		// The screen draws the names of those that are near; what is in the world is only kept for what reads it.
		Label->SetVisibility(false);
		if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Label->SetWorldRotation(FRotator(0.f, Camera->GetCameraRotation().Yaw + 180.f, 0.f));
		}
	}

	const bool bShoots = Role == TEXT("archer") || Role == TEXT("mage");
	if (bAlive && Monster)
	{
		const FAshenThroat& Throat = FAshenThroat::Of(Race);
		if (Throat.Stride > 0.f)
		{
			const double Speed = Monster->GetCharacterMovement()->IsFalling() ? 0.0 : Monster->GetVelocity().Size2D();
			Trodden += Speed * DeltaTime;
			if (Trodden > Throat.Stride)
			{
				FAshenTread Feet;
				Feet.Gone = Trodden;
				Feet.Pace(Monster, FMath::Max(Speed, 31.0), 1.f, Throat.Heavy, 0.34f * FMath::Min(Throat.Heavy, 1.8f), DeltaTime);
				Trodden = 0.f;
			}
		}
		UntilCall -= DeltaTime;
		const APawn* Seen = UGameplayStatics::GetPlayerPawn(this, 0);
		if (UntilCall <= 0.f && Seen && FVector::Dist(Seen->GetActorLocation(), Monster->GetActorLocation()) < 1700.0)
		{
			// Once on seeing somebody, and then only now and again.
			AshenVoice::PlayAt(this, FString(TEXT("v_")) + Throat.Voice + TEXT("_call"), Monster->GetActorLocation(), (bCalled ? 0.4f : 0.75f) * Throat.Loud);
			bCalled = true;
			UntilCall = FMath::FRandRange(9.f, 20.f);
		}
	}
	if (!bAlive)
	{
		if (Ring)
		{
			Ring->DestroyComponent();
			Ring = nullptr;
		}
		return;
	}
	Suffer(DeltaTime);
	if (!bUnlaunched)
	{
		// The template throws whoever is struck up in the air, whatever struck them. Weight does that here.
		bUnlaunched = true;
		AshenCombat::SetNumber(GetOwner(), TEXT("Melee Knockback Impulse"), 0.0);
		AshenCombat::SetNumber(GetOwner(), TEXT("Melee Launch Impulse"), 0.0);
	}
	if (!Shoved.IsNearlyZero(8.0))
	{
		FHitResult Wall;
		Monster->AddActorWorldOffset(Shoved * DeltaTime, true, &Wall);
		Shoved = Wall.bBlockingHit ? FVector::ZeroVector : Shoved * FMath::Exp(-6.f * DeltaTime);
	}
	if (HeavyLeft > 0.f)
	{
		Heavy(DeltaTime);
		return;
	}
	if (MindThreat(DeltaTime))
	{
		return;
	}
	if (!bShoots && Role != TEXT("cleric"))
	{
		// Bosses have no role: they close in and swing like the rest, on top of their own skills.
		if (!Role.IsNone() || GetOwner()->FindComponentByClass<UAshenBossComponent>())
		{
			Fight(DeltaTime);
		}
		return;
	}
	if (Style(DeltaTime))
	{
		return;
	}
	if (Feat(DeltaTime))
	{
		return;
	}
	Skirmish();
	if (ShotLeft > 0.f)
	{
		ShotLeft = Stun > 0.f || Fear > 0.f ? 0.f : ShotLeft - DeltaTime;
		const ACharacter* Mark = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		if (ShotLeft <= 0.f && Stun <= 0.f && Fear <= 0.f && AshenCombat::IsAlive(Mark))
		{
			const FVector Hand = Monster->GetActorLocation() + Monster->GetActorForwardVector() * 40.f + FVector(0.f, 0.f, 25.f);
			AAshenBolt::FireAtPlayer(Monster, Hand, (Mark->GetActorLocation() - Hand).Rotation(), 1.f, Role == TEXT("mage") ? 760.f : 1500.f, Arms.bShootsArrows, Magic());
		}
	}
	UntilAct -= DeltaTime;
	if (UntilAct > 0.f || Stun > 0.f || Fear > 0.f)
	{
		return;
	}
	UntilAct = Role == TEXT("mage") ? 3.f : Role == TEXT("archer") ? 1.8f : 3.5f;

	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!AshenCombat::IsAlive(Player) || Monster->GetDistanceTo(Player) > 1300.f)
	{
		return;
	}

	if (!bShoots)
	{
		// A cleric heals the most hurt ally nearby.
		ACharacter* Worst = nullptr;
		double Lowest = 0.999;
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			if (It->FindComponentByClass<UAshenMonsterComponent>() && AshenCombat::IsAlive(*It) && Monster->GetDistanceTo(*It) < 900.f)
			{
				const double Share = AshenCombat::GetNumber(*It, TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(*It, TEXT("Max HP"), 1.0), 1.0);
				if (Share < Lowest)
				{
					Lowest = Share;
					Worst = *It;
				}
			}
		}
		if (Worst)
		{
			const double Most = AshenCombat::GetNumber(Worst, TEXT("Max HP"));
			AshenCombat::SetNumber(Worst, TEXT("Current HP"), FMath::Min(AshenCombat::GetNumber(Worst, TEXT("Current HP")) + Most * 0.25, Most));
			AAshenSparks::Play(GetWorld(), Worst->GetActorLocation() - FVector(0.f, 0.f, 80.f), EAshenSpell::Heal, 75.f, 1.f, Worst);
		}
		return;
	}

	// Only shoot with a clear line.
	if (Monster->GetDistanceTo(Player) < 250.f)
	{
		return;
	}
	FHitResult Hit;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(Monster);
	const FVector From = Monster->GetActorLocation();
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return;
	}
	Strike();
	ShotLeft = Arms.bShootsArrows ? 0.42f : 0.55f;
	if (!Arms.bShootsArrows)
	{
		AAshenSigil::Cast(Monster, TEXT("proj"), Magic(), DisplayName, 0, 0.75f, (Player->GetActorLocation() - From).Rotation());
	}
}

void UAshenMonsterComponent::Skirmish()
{
	// Those who strike from afar keep their distance, and come nearer only for a clear line.
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	AAIController* AI = Monster ? Cast<AAIController>(Monster->GetController()) : nullptr;
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!AI || !Player)
	{
		return;
	}
	if (UBrainComponent* Mind = AI->FindComponentByClass<UBrainComponent>(); Mind && Mind->IsRunning())
	{
		Mind->StopLogic(TEXT("Fighting"));
		AI->StopMovement();
	}
	const float Far = Monster->GetDistanceTo(Player);
	if (!AshenCombat::IsAlive(Player) || Far > 2500.f || Stun > 0.f)
	{
		AI->StopMovement();
		return;
	}
	Monster->GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed * 0.85f * (Slow > 0.f ? 0.5f : 1.f);
	const FVector Toward = (Player->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D();
	FHitResult Hit;
	const bool bHidden = GetWorld()->LineTraceSingleByObjectType(Hit, Monster->GetActorLocation(), Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic));
	if (bHidden || Far > 950.f)
	{
		if (AI->GetMoveStatus() == EPathFollowingStatus::Type::Idle)
		{
			AI->MoveToActor(Player, 500.f);
		}
		return;
	}
	AI->StopMovement();
	if (Fear > 0.f || (Far < 420.f && UntilAct > 0.35f))
	{
		if (Root <= 0.f)
		{
			Monster->AddMovementInput(-Toward);
		}
	}
	else
	{
		Monster->SetActorRotation(FRotator(0.f, Toward.Rotation().Yaw, 0.f));
	}
}

void UAshenMonsterComponent::Fight(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	AAIController* AI = Monster ? Cast<AAIController>(Monster->GetController()) : nullptr;
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!AI)
	{
		return;
	}
	// The sample's behaviour idles and circles between swings; this takes its place.
	if (UBrainComponent* Mind = AI->FindComponentByClass<UBrainComponent>(); Mind && Mind->IsRunning())
	{
		Mind->StopLogic(TEXT("Fighting"));
		AI->StopMovement();
	}
	UntilAct -= DeltaTime;
	if (bHeld)
	{
		AI->StopMovement();
		return;
	}
	if (!AshenCombat::IsAlive(Player) || Monster->GetDistanceTo(Player) > 2500.f)
	{
		AI->StopMovement();
		return;
	}
	if (Race == TEXT("croc") && Lunge(DeltaTime))
	{
		return;
	}
	if (Style(DeltaTime))
	{
		return;
	}
	if (Feat(DeltaTime))
	{
		return;
	}
	if (Body && Body->Through() && Monster->GetDistanceTo(Player) > 120.f)
	{
		// It steps into the blow instead of swinging from where it stands.
		Shoved += Monster->GetActorForwardVector() * 330.f;
	}
	if (Monster->GetCharacterMovement()->IsFalling())
	{
		return;
	}
	// A boss's own behaviour sets its pace.
	const bool bBoss = Monster->FindComponentByClass<UAshenBossComponent>() != nullptr;
	if (!bBoss)
	{
		Monster->GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed * (Slow > 0.f ? 0.5f : 1.f);
	}
	if (Stun > 0.f)
	{
		AI->StopMovement();
		Monster->StopAnimMontage();
		return;
	}
	if (Fear > 0.f)
	{
		const FVector Away = (Monster->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		AI->StopMovement();
		Monster->AddMovementInput(Away);
		return;
	}

	// A goblin's courage goes with its blood: hurt badly it runs, once, and then comes back.
	if (!bBroke && !bLeads && (Race == TEXT("goblin") || Race == TEXT("imp") || Race == TEXT("wolf"))
		&& AshenCombat::GetNumber(Monster, TEXT("Current HP")) < AshenCombat::GetNumber(Monster, TEXT("Max HP"), 1.0) * 0.3)
	{
		bBroke = true;
		if (FMath::FRand() < 0.6f)
		{
			Fear = 2.2f;
		}
	}
	const UAnimInstance* Anim = Monster->GetMesh() ? Monster->GetMesh()->GetAnimInstance() : nullptr;
	const bool bBusy = Anim && Anim->IsAnyMontagePlaying();
	// A big body's middle is further off when it is close enough to strike.
	const bool bNear = AshenCombat::Gap(Monster, Player->GetActorLocation()) < 155.f;
	if (!bNear && Root > 0.f)
	{
		AI->StopMovement();
		return;
	}
	if (!bNear)
	{
		UntilPath -= DeltaTime;
		if (!bBusy && (AI->GetMoveStatus() == EPathFollowingStatus::Type::Idle || UntilPath <= 0.f))
		{
			UntilPath = 0.7f;
			// Each has its own side to come from, so a pack closes round instead of queueing.
			const float Side = (Monster->GetUniqueID() % 7) * (360.f / 7.f);
			const FVector Place = Player->GetActorLocation() + FRotator(0.f, Side, 0.f).Vector() * 130.f;
			if (Monster->GetDistanceTo(Player) < 330.f || AI->MoveToLocation(Place, 40.f) == EPathFollowingRequestResult::Failed)
			{
				AI->MoveToActor(Player, 80.f);
			}
		}
		return;
	}
	AI->StopMovement();
	if (bBusy)
	{
		return;
	}
	const FRotator Facing((Player->GetActorLocation() - Monster->GetActorLocation()).Rotation());
	Monster->SetActorRotation(FRotator(0.f, Facing.Yaw, 0.f));
	if (UntilAct > 0.f)
	{
		return;
	}
	// Every third blow of a brute, a leader or the like is a great one, and is seen coming.
	if (!bBoss && (Role == TEXT("brute") || bLeads) && ++Blows % 3 == 0)
	{
		UntilAct = 2.4f;
		HeavyLeft = 0.95f;
		HeavyAt = Monster->GetActorLocation() + Monster->GetActorForwardVector() * 130.f - FVector(0.f, 0.f, Monster->GetSimpleCollisionHalfHeight() - 4.f);
		AAshenOmen::Raise(GetWorld(), { { HeavyAt, 230.f } }, 0.95f, FLinearColor(1.f, 0.16f, 0.03f));
		return;
	}
	// The web game's monsters swing about once a second, after a short wind-up.
	UntilAct = 1.3f;
	for (TFieldIterator<UFunction> It(Monster->GetClass()); It; ++It)
	{
		if (It->NumParms == 0 && It->GetName().Replace(TEXT(" "), TEXT("")).Equals(TEXT("DoAIComboAttack"), ESearchCase::IgnoreCase))
		{
			Monster->ProcessEvent(*It, nullptr);
			return;
		}
	}
}

bool UAshenMonsterComponent::Lunge(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	AAIController* AI = Cast<AAIController>(Monster->GetController());
	const float Far = Monster->GetDistanceTo(Player);
	auto Call = [this](const TCHAR* Word)
	{
		if (Label)
		{
			Label->SetText(FText::FromString(Word ? FString(Word) : DisplayName));
			Label->SetWorldSize(Word ? 26.f : 16.f);
		}
	};
	if (Stun > 0.f)
	{
		// Stunned out of it.
		if (Crouch > 0.f || Rush > 0.f || Roll > 0.f)
		{
			Call(nullptr);
		}
		Crouch = Rush = Roll = 0.f;
		if (Body)
		{
			Body->Spin = 0.f;
		}
		return false;
	}
	if (Roll > 0.f)
	{
		// It spins with what it has hold of, tears twice, and drags.
		const float Before = Roll;
		Roll -= DeltaTime;
		if (Body)
		{
			Body->Spin = Roll > 0.f ? (1.f - Roll / 1.05f) * 720.f : 0.f;
		}
		for (const float Bite : { 0.75f, 0.35f })
		{
			if (Before > Bite && Roll <= Bite && Far < 280.f)
			{
				AshenCombat::Hurt(Player, 0.55f, Monster);
				AAshenSparks::Play(GetWorld(), Player->GetActorLocation(), EAshenSpell::HitSpark, 90.f);
				if (UAshenKitComponent* Kit = Player->FindComponentByClass<UAshenKitComponent>())
				{
					Kit->Drag(1.6f);
				}
			}
		}
		if (Roll <= 0.f)
		{
			Call(nullptr);
			UntilAct = 1.2f;
		}
		return true;
	}
	if (Rush > 0.f)
	{
		Rush -= DeltaTime;
		UCharacterMovementComponent* Legs = Monster->GetCharacterMovement();
		Legs->Velocity = FVector(RushWay.X * 1500.0, RushWay.Y * 1500.0, Legs->Velocity.Z);
		const bool bCaught = Far < 175.f;
		if (bCaught || Rush <= 0.f)
		{
			Rush = 0.f;
			Legs->StopMovementImmediately();
			// Only what lies before its jaws is caught: a step aside is enough.
			if (Far < 230.f && FVector::DotProduct(RushWay, (Player->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D()) > 0.3)
			{
				Roll = 1.05f;
				Strike();
				AshenCombat::Hurt(Player, 1.f, Monster);
				Call(TEXT("Death Roll!"));
			}
			else
			{
				// It turns slowly, and its flank is open.
				Call(nullptr);
				UntilAct = 1.6f;
			}
		}
		return true;
	}
	if (Crouch > 0.f)
	{
		Crouch -= DeltaTime;
		if (AI)
		{
			AI->StopMovement();
		}
		if (Crouch <= 0.f)
		{
			Rush = 0.5f;
			Strike();
		}
		return true;
	}
	UntilLunge -= DeltaTime;
	if (UntilLunge > 0.f || Root > 0.f || Fear > 0.f || Far < 260.f || Far > 940.f || Monster->GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Monster->GetActorLocation(), Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		return false;
	}
	UntilLunge = FMath::FRandRange(5.f, 8.f);
	Crouch = 0.45f;
	RushWay = (Player->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D();
	Monster->SetActorRotation(FRotator(0.f, RushWay.Rotation().Yaw, 0.f));
	Call(TEXT("Lunge!"));
	return true;
}

void UAshenMonsterComponent::Coat(USceneComponent* Worn) const
{
	UMeshComponent* Skin = Cast<UMeshComponent>(Worn);
	const bool bWolf = Race == TEXT("wolf"), bBat = Race == TEXT("bat");
	if (!Skin || (!bWolf && !bBat))
	{
		return;
	}
	TArray<FLinearColor> Coats;
	if (bWolf)
	{
		if (Homeland == TEXT("snow")) Coats = { FLinearColor(2.35f, 2.4f, 2.4f), FLinearColor(2.1f, 2.15f, 2.2f), FLinearColor(1.5f, 1.5f, 1.52f) };
		else if (Homeland == TEXT("dunes")) Coats = { FLinearColor(1.95f, 1.6f, 1.12f), FLinearColor(1.6f, 1.06f, .72f) };
		else Coats = { FLinearColor(.85f, .85f, .9f), FLinearColor(1.5f, 1.44f, 1.38f), FLinearColor(1.6f, 1.06f, .72f) };
	}
	else
	{
		if (Homeland == TEXT("snow")) Coats = { FLinearColor(.95f, 1.6f, 1.8f), FLinearColor(1.9f, 1.9f, 1.9f) };
		else Coats = { FLinearColor::White, FLinearColor::White, FLinearColor(.8f, 1.35f, 1.45f), FLinearColor(1.65f, 1.12f, .55f) };
	}
	const FLinearColor Dye = Kin ? Kin->Dye() : Coats[FMath::RandHelper(Coats.Num())];
	for (int32 Slot = 0; Slot < Skin->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Base = Skin->GetMaterial(Slot);
		FLinearColor Own;
		if (Base && Base->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Dye")), Own))
		{
			UMaterialInstanceDynamic* Dyed = UMaterialInstanceDynamic::Create(Base, Skin);
			Dyed->SetVectorParameterValue(TEXT("Dye"), Dye);
			Skin->SetMaterial(Slot, Dyed);
		}
	}
}

void UAshenMonsterComponent::Heavy(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	const float Before = HeavyLeft;
	// Stunned out of it.
	HeavyLeft = Stun > 0.f ? 0.f : HeavyLeft - DeltaTime;
	constexpr float Reach = 230.f;
	if (AAIController* AI = Cast<AAIController>(Monster->GetController()))
	{
		AI->StopMovement();
	}
	if (Ring)
	{
		const float Grown = FMath::Lerp(1.f, 0.25f, FMath::Clamp(HeavyLeft / 0.95f, 0.f, 1.f)) * Reach / 50.f;
		Ring->SetWorldScale3D(FVector(Grown, Grown, 0.015f));
	}
	if (Before > 0.32f && HeavyLeft <= 0.32f)
	{
		// The arms start down in time to land with the ring.
		Strike();
	}
	if (HeavyLeft > 0.f)
	{
		return;
	}
	if (Ring)
	{
		Ring->DestroyComponent();
		Ring = nullptr;
	}
	if (Stun > 0.f)
	{
		return;
	}
	FAshenLook Quake = FAshenLook::Of(TEXT("Earth"));
	AAshenSparks::Play(GetWorld(), HeavyAt + FVector(0.f, 0.f, 62.f), EAshenSpell::Nova, Reach * 0.85f, 0.f, nullptr, &Quake);
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Player && FVector::Dist2D(Player->GetActorLocation(), HeavyAt) < Reach)
	{
		AshenCombat::Hurt(Player, 2.2f, Monster);
	}
}

void UAshenMonsterComponent::Suffer(float DeltaTime)
{
	for (float* Left : { &Stun, &Slow, &Root, &Fear, &Weak, &Vulnerable })
	{
		*Left = FMath::Max(0.f, *Left - DeltaTime);
	}
	if (Burn > 0.f)
	{
		Burn -= DeltaTime;
		UntilBurn -= DeltaTime;
		if (UntilBurn <= 0.f)
		{
			UntilBurn = 0.5f;
			FAshenCause By(TEXT("Lasting harm"), TEXT("Fire"));
			AshenCombat::Damage(GetOwner(), BurnPerSecond * 0.5f, UGameplayStatics::GetPlayerPawn(this, 0));
		}
	}
}

// ---- the great trick of each kind

namespace
{
	/** Where it falls: about itself, on the hero, along a lane, or in a cone before it. */
	enum class EFall : uint8 { Here, There, Lane, Cone };
	/** What it does with its own body, and what it leaves on the hero. */
	enum class EGoes : uint8 { Stays, Leaps, Rushes, Blinks, Spits };
	enum class ELeaves : uint8 { Nothing, Slows, Drags, Throws, Pools };
	struct FFeat { const TCHAR* Race; const TCHAR* Name; const TCHAR* Element; EFall Fall; float WindUp, Size, Far, Harm; EGoes Goes; ELeaves Leaves; EAshenSpell Seen; int32 Blow; const TCHAR* Rune; };
	const FFeat Feats[] = {
		{ TEXT("goblin"), TEXT("Fire Pot"), TEXT("Fire"), EFall::There, 1.0f, 190.f, 800.f, 1.3f, EGoes::Stays, ELeaves::Nothing, EAshenSpell::Strike, 0, nullptr },
		{ TEXT("skeleton"), TEXT("Bone Hook"), TEXT("Death"), EFall::Lane, 0.85f, 75.f, 700.f, 1.0f, EGoes::Stays, ELeaves::Drags, EAshenSpell::Arc, 0, nullptr },
		{ TEXT("orc"), TEXT("Brutal Charge"), TEXT("Primal"), EFall::Lane, 0.8f, 100.f, 720.f, 1.5f, EGoes::Rushes, ELeaves::Throws, EAshenSpell::Slash, 4, nullptr },
		{ TEXT("wolf"), TEXT("Pounce"), TEXT("Primal"), EFall::There, 0.65f, 130.f, 640.f, 1.2f, EGoes::Leaps, ELeaves::Slows, EAshenSpell::Slash, 5, nullptr },
		{ TEXT("spider"), TEXT("Web Spit"), TEXT("Nature"), EFall::There, 0.8f, 170.f, 760.f, 0.7f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Strike, 0, nullptr },
		{ TEXT("golem"), TEXT("Ground Pound"), TEXT("Earth"), EFall::Here, 1.15f, 340.f, 330.f, 1.8f, EGoes::Stays, ELeaves::Throws, EAshenSpell::Nova, 0, nullptr },
		{ TEXT("cultist"), TEXT("Cursed Ground"), TEXT("Shadow"), EFall::There, 1.1f, 230.f, 900.f, 1.4f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Strike, 0, TEXT("mark") },
		{ TEXT("wraith"), TEXT("Wail"), TEXT("Death"), EFall::Here, 0.95f, 310.f, 320.f, 1.2f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Nova, 0, TEXT("fear") },
		{ TEXT("imp"), TEXT("Ember Step"), TEXT("Fire"), EFall::There, 0.7f, 160.f, 800.f, 1.1f, EGoes::Blinks, ELeaves::Nothing, EAshenSpell::Nova, 0, TEXT("nova") },
		{ TEXT("minotaur"), TEXT("Bull Rush"), TEXT("Primal"), EFall::Lane, 0.95f, 130.f, 950.f, 2.0f, EGoes::Rushes, ELeaves::Throws, EAshenSpell::Slash, 4, nullptr },
		{ TEXT("gobtaur"), TEXT("Trample"), TEXT("Earth"), EFall::Lane, 0.75f, 110.f, 950.f, 1.5f, EGoes::Rushes, ELeaves::Throws, EAshenSpell::Slash, 3, nullptr },
		{ TEXT("bear"), TEXT("Mauling Roar"), TEXT("Primal"), EFall::Cone, 0.9f, 38.f, 430.f, 1.6f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Slash, 6, nullptr },
		{ TEXT("crab"), TEXT("Brine Spray"), TEXT("Water"), EFall::Cone, 0.85f, 30.f, 520.f, 1.1f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Slash, 6, nullptr },
		{ TEXT("slime"), TEXT("Slam"), TEXT("Nature"), EFall::There, 0.7f, 190.f, 620.f, 1.35f, EGoes::Leaps, ELeaves::Pools, EAshenSpell::Nova, 0, nullptr },
		{ TEXT("slime"), TEXT("Spit"), TEXT("Nature"), EFall::Lane, 0.7f, 45.f, 950.f, 0.55f, EGoes::Spits, ELeaves::Nothing, EAshenSpell::Slash, 0, nullptr },
		{ TEXT("efire"), TEXT("Flame Burst"), TEXT("Fire"), EFall::Here, 1.0f, 330.f, 320.f, 1.7f, EGoes::Stays, ELeaves::Nothing, EAshenSpell::Nova, 0, TEXT("nova") },
		{ TEXT("efire"), TEXT("Falling Fire"), TEXT("Fire"), EFall::There, 1.0f, 200.f, 900.f, 1.5f, EGoes::Stays, ELeaves::Nothing, EAshenSpell::Strike, 0, nullptr },
		{ TEXT("eice"), TEXT("Ice Spikes"), TEXT("Ice"), EFall::Lane, 0.95f, 85.f, 850.f, 1.5f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Arc, 0, nullptr },
		{ TEXT("eice"), TEXT("Freezing Ring"), TEXT("Ice"), EFall::Here, 1.1f, 340.f, 330.f, 1.4f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Nova, 0, TEXT("nova") },
		{ TEXT("ewater"), TEXT("Tidal Wave"), TEXT("Water"), EFall::Cone, 1.0f, 34.f, 640.f, 1.4f, EGoes::Stays, ELeaves::Throws, EAshenSpell::Slash, 6, nullptr },
		{ TEXT("ewater"), TEXT("Whirlpool"), TEXT("Water"), EFall::There, 1.0f, 230.f, 850.f, 1.2f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Strike, 0, TEXT("mark") },
		{ TEXT("estorm"), TEXT("Lightning Bolt"), TEXT("Lightning"), EFall::Lane, 0.8f, 60.f, 950.f, 1.6f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Arc, 0, nullptr },
		{ TEXT("estorm"), TEXT("Storm Step"), TEXT("Lightning"), EFall::There, 0.75f, 190.f, 800.f, 1.3f, EGoes::Blinks, ELeaves::Nothing, EAshenSpell::Nova, 0, TEXT("nova") },
		{ TEXT("ewind"), TEXT("Gale"), TEXT("Wind"), EFall::Cone, 0.8f, 32.f, 620.f, 1.2f, EGoes::Stays, ELeaves::Throws, EAshenSpell::Slash, 6, nullptr },
		{ TEXT("ewind"), TEXT("Rushing Wind"), TEXT("Wind"), EFall::Lane, 0.75f, 110.f, 900.f, 1.3f, EGoes::Rushes, ELeaves::Throws, EAshenSpell::Slash, 3, nullptr },
		{ TEXT("estone"), TEXT("Ground Pound"), TEXT("Earth"), EFall::Here, 1.15f, 350.f, 340.f, 1.8f, EGoes::Stays, ELeaves::Throws, EAshenSpell::Nova, 0, nullptr },
		{ TEXT("estone"), TEXT("Rolling Quake"), TEXT("Earth"), EFall::Lane, 1.05f, 95.f, 800.f, 1.5f, EGoes::Stays, ELeaves::Throws, EAshenSpell::Arc, 0, nullptr },
		{ TEXT("bat"), TEXT("Screech"), TEXT("Wind"), EFall::Cone, 0.6f, 28.f, 420.f, 0.8f, EGoes::Stays, ELeaves::Slows, EAshenSpell::Slash, 6, nullptr },
		{ TEXT("dragon"), TEXT("Fire Breath"), TEXT("Fire"), EFall::Cone, 1.1f, 34.f, 720.f, 2.0f, EGoes::Stays, ELeaves::Nothing, EAshenSpell::Slash, 6, nullptr } };
}

FName UAshenMonsterComponent::Magic() const
{
	static const TMap<FName, FName> Own = { { TEXT("goblin"), TEXT("Fire") }, { TEXT("skeleton"), TEXT("Death") }, { TEXT("cultist"), TEXT("Shadow") }, { TEXT("wraith"), TEXT("Ice") }, { TEXT("imp"), TEXT("Fire") }, { TEXT("orc"), TEXT("Lightning") }, { TEXT("spider"), TEXT("Nature") } };
	const FName* Found = Own.Find(Race);
	return Found ? *Found : FName(TEXT("Arcane"));
}

bool UAshenMonsterComponent::Feat(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	AAIController* AI = Monster ? Cast<AAIController>(Monster->GetController()) : nullptr;
	// Bosses have moves of their own.
	if (!Monster || !Player || Trick == -2 || Monster->FindComponentByClass<UAshenBossComponent>())
	{
		return false;
	}
	const FName Known_ = Kin && Kin->Model ? FName(Kin->Model) : Race;
	if (Trick == -1)
	{
		Trick = -2;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Feats); ++Index)
		{
			if (Known_ == Feats[Index].Race)
			{
				Trick = Index;
			}
		}
		// Not all at once, and not the moment they are met.
		UntilFeat = FMath::FRandRange(3.f, 11.f);
		return false;
	}
	if (FeatLeft <= 0.f && FeatRush <= 0.f && UntilFeat <= DeltaTime)
	{
		// Who knows more than one picks what suits how far off the hero is.
		const float Off = Monster->GetDistanceTo(Player);
		TArray<int32> Fit;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Feats); ++Index)
		{
			if (Known_ == Feats[Index].Race && Off < Feats[Index].Far * 0.95f && (Feats[Index].Goes != EGoes::Spits || Off > 420.f))
			{
				Fit.Add(Index);
			}
		}
		Trick = Fit.Num() ? Fit[FMath::RandHelper(Fit.Num())] : Trick;
	}
	const FFeat& Mine = Feats[Trick];
	if (Stun > 0.f && (FeatLeft > 0.f || FeatRush > 0.f))
	{
		// Stunned out of it.
		FeatLeft = FeatRush = 0.f;
		if (IsValid(Omen))
		{
			Omen->Destroy();
		}
		return false;
	}
	if (FeatRush > 0.f)
	{
		FeatRush -= DeltaTime;
		UCharacterMovementComponent* Legs = Monster->GetCharacterMovement();
		if (Mine.Goes == EGoes::Rushes)
		{
			Legs->Velocity = FVector(FeatWay.X * 1500.0, FeatWay.Y * 1500.0, Legs->Velocity.Z);
			const bool bCaught = Monster->GetDistanceTo(Player) < 150.f + AshenCombat::Girth(Monster);
			if (bCaught || FeatRush <= 0.f)
			{
				FeatRush = 0.f;
				Legs->StopMovementImmediately();
				FeatAt = Monster->GetActorLocation() + FeatWay * 90.f;
				LandFeat();
			}
		}
		else if (FeatRush <= 0.f)
		{
			LandFeat();
		}
		return true;
	}
	if (FeatLeft > 0.f)
	{
		FeatLeft -= DeltaTime;
		if (AI)
		{
			AI->StopMovement();
		}
		if (FeatLeft <= 0.32f && FeatLeft + DeltaTime > 0.32f && Mine.Goes == EGoes::Stays)
		{
			Strike();
		}
		if (FeatLeft > 0.f)
		{
			return true;
		}
		if (Mine.Goes == EGoes::Rushes)
		{
			Strike();
			FeatRush = Mine.Far / 1500.f;
			return true;
		}
		if (Mine.Goes == EGoes::Leaps)
		{
			Strike();
			FeatRush = 0.42f;
			const FVector Way = FeatAt - Monster->GetActorLocation();
			Monster->LaunchCharacter(FVector(Way.X, Way.Y, 0.0) / 0.42 + FVector(0.0, 0.0, -Monster->GetCharacterMovement()->GetGravityZ() * 0.21), true, true);
			return true;
		}
		if (Mine.Goes == EGoes::Blinks)
		{
			const FAshenLook Look = FAshenLook::Of(Mine.Element);
			AAshenSparks::Play(GetWorld(), Monster->GetActorLocation(), EAshenSpell::ShotBurst, 0.f, 0.f, nullptr, &Look);
			Monster->TeleportTo(FeatAt + FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight() + 10.0), Monster->GetActorRotation());
		}
		LandFeat();
		return true;
	}
	UntilFeat -= DeltaTime;
	const float Far = Monster->GetDistanceTo(Player);
	const bool bClose = Mine.Fall == EFall::Here || Mine.Fall == EFall::Cone;
	if (UntilFeat > 0.f || Stun > 0.f || Fear > 0.f || HeavyLeft > 0.f || ShotLeft > 0.f || (Root > 0.f && Mine.Goes != EGoes::Stays) || Far > (bClose ? Mine.Far * 0.8f + AshenCombat::Girth(Monster) : Mine.Far) || (!bClose && Far < 210.f)
		|| !AshenCombat::IsAlive(Player) || Monster->GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Monster->GetActorLocation(), Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		UntilFeat = 0.8f;
		return false;
	}
	UntilFeat = FMath::FRandRange(8.f, 13.f) * (bLeads ? 0.7f : 1.f);
	FeatLeft = Mine.WindUp;
	FeatWay = (Player->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D();
	Monster->SetActorRotation(FRotator(0.f, FeatWay.Rotation().Yaw, 0.f));
	const FVector Feet = Monster->GetActorLocation() - FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight());
	const FVector HeroFeet = Player->GetActorLocation() - FVector(0.0, 0.0, Player->GetSimpleCollisionHalfHeight());
	FeatAt = Mine.Fall == EFall::There ? HeroFeet : Feet;
	const TArray<AAshenOmen::FSpot> Spots = Mine.Fall == EFall::Lane ? AAshenOmen::Lane(Feet, FeatWay, Mine.Far, Mine.Size) : Mine.Fall == EFall::Cone ? AAshenOmen::Cone(Feet, FeatWay, Mine.Far, Mine.Size)
		: TArray<AAshenOmen::FSpot>{ { FeatAt, Mine.Size } };
	const FLinearColor Own = FAshenLook::Of(Kin ? Kin->Element : FName(Mine.Element)).Main;
	Omen = AAshenOmen::Raise(GetWorld(), Spots, Mine.WindUp + (Mine.Goes == EGoes::Leaps ? 0.42f : Mine.Goes == EGoes::Rushes ? 0.3f : 0.f), FMath::Lerp(FLinearColor(1.f, 0.12f, 0.03f), Own / FMath::Max(Own.GetMax(), 0.05f), 0.35f));
	if (Mine.Rune)
	{
		AAshenSigil::Cast(Monster, Mine.Rune, Mine.Element, Mine.Name, 0, Mine.WindUp + 0.2f, Monster->GetActorRotation());
	}
	AshenVoice::PlayAt(this, FString(TEXT("v_")) + FAshenThroat::Of(Race).Voice + TEXT("_call"), Monster->GetActorLocation(), 0.8f * FAshenThroat::Of(Race).Loud);
	return true;
}

void UAshenMonsterComponent::LandFeat()
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const FFeat& Mine = Feats[Trick];
	const FName Of = Kin ? Kin->Element : FName(Mine.Element);
	FAshenLook Look = FAshenLook::Of(Of);
	if (Mine.Goes == EGoes::Spits)
	{
		// Two globs, or three from a leader.
		const FVector From = Monster->GetActorLocation() + FVector(0.f, 0.f, 20.f);
		const FRotator Aim = (Player ? Player->GetActorLocation() - From : FeatWay).Rotation();
		for (const float Aside : bLeads ? TArray<float>{ -13.f, 0.f, 13.f } : TArray<float>{ -6.f, 6.f })
		{
			AAshenBolt::FireAtPlayer(Monster, From, Aim + FRotator(0.f, Aside, 0.f), Mine.Harm, 900.f, false, Of);
		}
		return;
	}
	if (Mine.Leaves == ELeaves::Pools)
	{
		Flat = 0.5f;
		const FVector Ground = Monster->GetActorLocation() - FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight());
		const UAshenKitComponent* Struck = Player ? Player->FindComponentByClass<UAshenKitComponent>() : nullptr;
		AAshenAcid::Spill(GetWorld(), Ground, Mine.Size * 0.85f, 0.25f * DamageScale * (Struck ? Bites(Struck->HeroLevel()) : 1.f), LumpHue);
	}
	Look.Way = FeatWay.Rotation();
	Look.Blow = Mine.Blow;
	const FVector Middle = Monster->GetActorLocation();
	if (Mine.Seen == EAshenSpell::Arc)
	{
		AAshenSparks::Line(GetWorld(), Middle + FVector(0.0, 0.0, 20.0), Middle + FeatWay * Mine.Far, Look);
	}
	else if (Mine.Seen == EAshenSpell::Slash)
	{
		AAshenSparks::Play(GetWorld(), Middle + FeatWay * 40.0, EAshenSpell::Slash, Mine.Fall == EFall::Cone ? Mine.Far * 0.55f : 150.f, 0.f, nullptr, &Look);
	}
	else
	{
		AAshenSparks::Play(GetWorld(), (Mine.Fall == EFall::Here ? Middle : FeatAt + FVector(0.0, 0.0, 70.0)), Mine.Seen, Mine.Size, 0.f, nullptr, &Look);
	}
	AshenVoice::PlayAt(this, FString(TEXT("land_")) + Mine.Element, FeatAt, 0.7f);
	const FVector Hero = Player ? Player->GetActorLocation() : FVector::ZeroVector;
	bool bCaught = false;
	if (Player && AshenCombat::IsAlive(Player))
	{
		const FVector Off = Hero - Middle;
		const double Along = FVector::DotProduct(Off, FeatWay), Aside = (Off - FeatWay * Along).Size2D();
		bCaught = Mine.Goes == EGoes::Rushes ? Off.Size2D() < 200.0 + AshenCombat::Girth(Monster) && Along > 0.0
			: Mine.Fall == EFall::Lane ? Along > 0.0 && Along < Mine.Far && Aside < Mine.Size + 15.0
			: Mine.Fall == EFall::Cone ? Off.Size2D() < Mine.Far && FVector::DotProduct(Off.GetSafeNormal2D(), FeatWay) > FMath::Cos(FMath::DegreesToRadians(Mine.Size + 6.f))
			: FVector::Dist2D(Hero, FeatAt) < Mine.Size + 12.0;
		bCaught &= FMath::Abs(Off.Z) < 280.0;
	}
	if (bCaught && AshenCombat::GetNumber(Player, TEXT("DodgeTimeLeft")) <= 0.0)
	{
		AshenCombat::Hurt(Player, Mine.Harm, Monster);
		UAshenKitComponent* Kit = Player->FindComponentByClass<UAshenKitComponent>();
		if (Mine.Leaves == ELeaves::Slows && Kit)
		{
			Kit->Drag(1.8f);
		}
		else if (Mine.Leaves == ELeaves::Drags)
		{
			Player->LaunchCharacter((Middle - Hero).GetSafeNormal2D() * 1050.f + FVector(0.f, 0.f, 90.f), true, true);
		}
		else if (Mine.Leaves == ELeaves::Throws)
		{
			Player->LaunchCharacter((Hero - Middle).GetSafeNormal2D() * 620.f + FVector(0.f, 0.f, 110.f), true, true);
		}
	}
	UntilAct = FMath::Max(UntilAct, 1.1f);
}

bool UAshenMonsterComponent::Leaping() const
{
	return Trick >= 0 && Feats[Trick].Goes == EGoes::Leaps;
}

void UAshenMonsterComponent::MindKin(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Kin || !Monster || !Hero)
	{
		return;
	}
	const bool bNear = AshenCombat::IsAlive(Monster) && FVector::Dist(Hero->GetActorLocation(), Monster->GetActorLocation()) < 2600.0;
	if (!Wisps)
	{
		if (!bNear)
		{
			return;
		}
		Wisps = NewObject<UInstancedStaticMeshComponent>(Monster);
		Wisps->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Wisps->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wisps->SetCanEverAffectNavigation(false);
		Wisps->SetCastShadow(false);
		Wisps->bAffectDynamicIndirectLighting = false;
		Wisps->SetupAttachment(Monster->GetRootComponent());
		Wisps->SetUsingAbsoluteLocation(true);
		Wisps->SetUsingAbsoluteRotation(true);
		Wisps->SetUsingAbsoluteScale(true);
		Wisps->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenGlow.M_AshenGlow")))
		{
			UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Wisps);
			Own->SetVectorParameterValue(TEXT("BaseColorFactor"), Kin->Glow() * 0.3f);
			Own->SetVectorParameterValue(TEXT("EmissiveFactor"), Kin->Glow());
			Own->SetScalarParameterValue(TEXT("Power"), Kin->Element == TEXT("Shadow") ? 1.6f : 5.f);
			Wisps->SetMaterial(0, Own);
		}
		TArray<FTransform> None;
		None.Init(FTransform(FQuat::Identity, Monster->GetActorLocation(), FVector::ZeroVector), Kin->Model ? 26 : 12);
		Wisps->AddInstances(None, false, true);
		for (int32 Index = 0; Index < None.Num(); ++Index)
		{
			WispAt.Add(FVector4f(FMath::FRand(), FMath::FRand(), FMath::FRand(), FMath::FRand()));
		}
	}
	Wisps->SetVisibility(bNear);
	if (!bNear)
	{
		return;
	}
	WispFor += DeltaTime;
	const float Wide = Monster->GetSimpleCollisionRadius() * (Kin->Model ? 1.15f : 1.35f), High = Monster->GetSimpleCollisionHalfHeight();
	const FVector Middle = Monster->GetActorLocation();
	const FName Of = Kin->Element;
	TArray<FTransform> Now;
	for (const FVector4f& Each : WispAt)
	{
		// Fire climbs, frost and drops sink, sparks jump about, and wind and shadow go round.
		const bool bUp = Of == TEXT("Fire") || Of == TEXT("Nature"), bRound = Of == TEXT("Wind") || Of == TEXT("Shadow") || Of == TEXT("Earth") || Of == TEXT("Water"), bJump = Of == TEXT("Lightning");
		const float Life = FMath::Frac(WispFor * (bJump ? 2.6f : 0.35f + 0.5f * Each.X) + Each.Y), Step = bJump ? FMath::FloorToFloat(WispFor * 9.f + Each.Z * 7.f) : 0.f;
		const float Turn = Each.Z * 6.2832f + (bRound ? WispFor * (1.4f + Each.X) : 0.5f * FMath::Sin(WispFor * 1.7f + Each.W * 6.f)) + Step * 2.4f;
		const float Out = Wide * (bRound ? 0.95f + 0.3f * Each.W : (0.45f + 0.6f * Each.W) * (bUp ? 1.f - 0.35f * Life : 1.f));
		const float Up = bRound ? (Each.Y * 1.7f - 0.85f) * High + 10.f * FMath::Sin(WispFor * 2.f + Each.X * 6.f) : bJump ? (FMath::Frac(Each.Y + Step * 0.37f) * 1.7f - 0.8f) * High : (bUp ? -0.7f + 1.9f * Life : 0.9f - 1.7f * Life) * High;
		const float Size = (0.022f + 0.03f * Each.X) * (bRound ? 0.8f : FMath::Sin(Life * PI)) * (bJump ? 0.8f : 1.f);
		Now.Add(FTransform(FQuat::Identity, Middle + FVector(FMath::Cos(Turn) * Out, FMath::Sin(Turn) * Out, Up), FVector(Size, Size, bUp || bJump ? Size * 2.1f : Size)));
	}
	Wisps->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}

void UAshenMonsterComponent::Mark(const FVector& At, float Seconds, float Radius, float Harm)
{
	const FLinearColor Own = FAshenLook::Of(Kin ? Kin->Element : Magic()).Main;
	Blasts.Add({ At, Radius, Seconds, Harm });
	AAshenOmen::Raise(GetWorld(), { { At, Radius } }, Seconds, FMath::Lerp(FLinearColor(1.f, 0.12f, 0.03f), Own / FMath::Max(Own.GetMax(), 0.01f), 0.35f));
}

void UAshenMonsterComponent::Pattern(bool bSignature)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	const ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Monster || !Player)
	{
		return;
	}
	// A.D's six ways of fighting, in its own shapes. One of its steps is 3.75 of ours.
	enum class EWay : uint8 { Brute, Skirmisher, Swarm, Soldier, Phaser, Fanatic };
	static const TMap<FName, EWay> Ways = { { TEXT("wolf"), EWay::Skirmisher }, { TEXT("bat"), EWay::Skirmisher }, { TEXT("goblin"), EWay::Swarm }, { TEXT("spider"), EWay::Swarm }, { TEXT("imp"), EWay::Swarm }, { TEXT("crab"), EWay::Swarm },
		{ TEXT("skeleton"), EWay::Soldier }, { TEXT("wraith"), EWay::Phaser }, { TEXT("cultist"), EWay::Fanatic } };
	const EWay* Found = Ways.Find(Race);
	const EWay Way = Found ? *Found : EWay::Brute;
	const FVector Feet = Monster->GetActorLocation() - FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight()), Hero = Player->GetActorLocation() - FVector(0.0, 0.0, Player->GetSimpleCollisionHalfHeight());
	const FVector Ahead = (Hero - Feet).GetSafeNormal2D(), Aside(-Ahead.Y, Ahead.X, 0.0);
	auto Round = [](double Angle, double Out) { return FVector(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, 0.0); };
	const double Turn = Ahead.HeadingAngle();
	auto R = [](double A, double B) { return FMath::FRandRange(A, B); };
	const TCHAR* Name = nullptr;
	switch (Way)
	{
	case EWay::Brute:
		Name = bSignature ? TEXT("Earthshatter") : TEXT("Groundbreaker");
		if (bSignature)
		{
			Mark(Feet, 1.25f, 340.f, 1.4f);
			for (int32 J = 0; J < 8; ++J) { Mark(Feet + Round(Turn + J * .785, 640.0), 1.9f, 165.f, 1.1f); }
		}
		else
		{
			for (int32 J = 0; J < 4; ++J) { Mark(Feet + Ahead * (172.0 + J * 188.0), .95f + J * .14f, 135.f, 1.0f); }
		}
		StyleLeft = bSignature ? 1.9f : 1.3f;
		break;
	case EWay::Skirmisher:
		Name = bSignature ? TEXT("Savage Hunt") : TEXT("Pounce");
		for (int32 J = 0; J < (bSignature ? 3 : 1); ++J) { Mark(Hero + Player->GetVelocity() * (.35 + J * .5) + (J ? Round(R(0, 6.28), 110.0) : FVector::ZeroVector), .75f + J * .6f, 168.f, 1.0f); }
		StyleLeft = bSignature ? 1.7f : .7f;
		break;
	case EWay::Swarm:
		Name = bSignature ? TEXT("Rain of Pots") : TEXT("Firepots");
		for (int32 J = 0; J < (bSignature ? 9 : 3); ++J) { const double Wide = bSignature ? 540.0 : 250.0; Mark(Hero + (J ? FVector(R(-Wide, Wide), R(-Wide, Wide), 0.0) : FVector::ZeroVector), 1.f + J * (bSignature ? .16f : .25f), bSignature ? 155.f : 142.f, .85f); }
		StyleLeft = .9f;
		break;
	case EWay::Soldier:
		Name = bSignature ? TEXT("Phalanx") : TEXT("Shield Crash");
		for (int32 Row = 0; Row < (bSignature ? 3 : 1); ++Row) { for (int32 J = -2; J <= 2; ++J) { Mark(Feet + Ahead * (210.0 + Row * 240.0) + Aside * (J * 172.0), 1.f + Row * .45f, 120.f, 1.f); } }
		StyleLeft = bSignature ? 1.9f : 1.2f;
		break;
	case EWay::Phaser:
		Name = bSignature ? TEXT("Haunting") : TEXT("Grave Mark");
		Mark(Hero, 1.1f, bSignature ? 220.f : 185.f, 1.05f);
		if (bSignature) { for (int32 J = 0; J < 6; ++J) { Mark(Hero + Round(J * 1.047 + Turn, 450.0), 1.6f, 172.f, 1.05f); } }
		StyleLeft = 1.f;
		break;
	default:
		Name = bSignature ? TEXT("Rite of the Ninth") : TEXT("Blood Circle");
		if (bSignature) { for (int32 Arm = 0; Arm < 4; ++Arm) { for (int32 J = Arm ? 1 : 0; J < 4; ++J) { Mark(Hero + Round(Arm * 1.571 + Turn, J * 218.0), 1.05f + J * .2f, 135.f, 1.f); } } }
		else { for (int32 J = 0; J < 5; ++J) { Mark(Hero + Round(J * 1.257 + Turn, 248.0), 1.2f, 128.f, 1.f); } }
		StyleLeft = 1.2f;
	}
	Monster->SetActorRotation(Ahead.Rotation());
	Strike();
	FAshenMeter::Of().Word(Monster->GetActorLocation() + FVector(0.f, 0.f, Monster->GetSimpleCollisionHalfHeight() + 20.f), Name, bSignature ? FLinearColor(1.f, 0.35f, 0.2f) : FLinearColor(1.f, 0.65f, 0.3f), GetWorld()->GetTimeSeconds(), bSignature ? 15.f : 12.f);
	AshenVoice::PlayAt(this, FString(TEXT("v_")) + FAshenThroat::Of(Race).Voice + TEXT("_call"), Monster->GetActorLocation(), 0.8f * FAshenThroat::Of(Race).Loud);
}

bool UAshenMonsterComponent::Style(float DeltaTime)
{
	ACharacter* Monster = Cast<ACharacter>(GetOwner());
	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UAshenKitComponent* Kit = Player ? Player->FindComponentByClass<UAshenKitComponent>() : nullptr;
	if (!Monster || !Kit || Level <= 0)
	{
		return false;
	}
	const FVector HeroFeet = Player->GetActorLocation() - FVector(0.0, 0.0, Player->GetSimpleCollisionHalfHeight());
	const FAshenLook Look = FAshenLook::Of(Kin ? Kin->Element : Magic());
	// What was marked goes off, whoever is still in it.
	for (int32 Index = Blasts.Num() - 1; Index >= 0; --Index)
	{
		FBlast& Each = Blasts[Index];
		Each.Left -= DeltaTime;
		if (Each.Left <= 0.f)
		{
			AAshenSparks::Play(GetWorld(), Each.At + FVector(0.0, 0.0, 20.0), EAshenSpell::Nova, Each.Radius, 0.f, nullptr, &Look);
			const FVector Off = HeroFeet - Each.At;
			if (AshenCombat::IsAlive(Player) && Off.Size2D() < Each.Radius + 10.0 && FMath::Abs(Off.Z) < 220.0 && AshenCombat::GetNumber(Player, TEXT("DodgeTimeLeft")) <= 0.0)
			{
				AshenCombat::Hurt(Player, Each.Harm, Monster);
			}
			Blasts.RemoveAt(Index);
		}
	}
	const double HP = AshenCombat::GetNumber(Monster, TEXT("Current HP")), Most = FMath::Max(AshenCombat::GetNumber(Monster, TEXT("Max HP"), 1.0), 1.0);
	const double Lost = WasHP >= 0.0 ? FMath::Max(0.0, WasHP - HP) / Most : 0.0;
	WasHP = HP;
	const double Clock = GetWorld()->GetTimeSeconds();
	const FVector Over = Monster->GetActorLocation() + FVector(0.0, 0.0, Monster->GetSimpleCollisionHalfHeight() + 20.0);
	// Masters and Guardians have moves of their own.
	if (Mastery || Monster->FindComponentByClass<UAshenBossComponent>())
	{
		return false;
	}
	const float Far = Monster->GetDistanceTo(Player);
	FoughtFor += HP < Most ? DeltaTime : 0.f;
	Reel = FMath::Max(0.f, Reel - DeltaTime);
	// SS: nothing stuns or roots it, but all of it adds up.
	if (RankNo >= 7 && Reel <= 0.f)
	{
		Stagger += FMath::Max(Stun, 0.f) * 22.f + FMath::Max(Root, 0.f) * 9.f + static_cast<float>(Lost) * 130.f;
		Stun = Root = 0.f;
		if (Stagger >= 100.f)
		{
			Stagger = 0.f;
			Reel = Stun = 4.f;
			Vulnerable = 4.f;
			VulnerableBy = 0.3f;
			Blasts.Reset();
			ChantLeft = StyleLeft = 0.f;
			FAshenMeter::Of().Word(Over, TEXT("Staggered!"), FLinearColor(0.6f, 0.85f, 1.f), Clock, 18.f);
		}
	}
	if (Stun > 0.f)
	{
		// A stun wipes away what it was about to do.
		if (ChantLeft > 0.f)
		{
			ChantLeft = 0.f;
			FAshenMeter::Of().Word(Over, TEXT("Broken!"), FLinearColor(0.6f, 0.85f, 1.f), Clock, 14.f);
		}
		StyleLeft = 0.f;
		return false;
	}
	// A: a second wind at half its health, and no patience for ever.
	if (RankNo >= 5 && !bSecond && HP < Most * 0.5)
	{
		bSecond = true;
		DamageScale *= 1.18f;
		UntilStyle = 0.6f;
		AAshenSparks::Play(GetWorld(), Monster->GetActorLocation(), EAshenSpell::Nova, 330.f, 0.f, nullptr, &Look);
		FAshenMeter::Of().Word(Over, TEXT("Second wind!"), FLinearColor(1.f, 0.4f, 0.25f), Clock, 16.f);
	}
	if (RankNo >= 5 && !bEnraged && FoughtFor > (Above >= 4 ? 420.f : Above == 3 ? 260.f : Above == 2 ? 150.f : 90.f))
	{
		bEnraged = true;
		DamageScale *= 1.5f;
		FAshenMeter::Of().Word(Over, TEXT("Enraged!"), FLinearColor(1.f, 0.15f, 0.1f), Clock, 18.f);
	}
	if (RankNo >= 6 && HP < Most)
	{
		// S: friends at two thirds and at one third, and the ground is never safe for long.
		if (Calls < 2 && HP < Most * (Calls ? 1.0 / 3.0 : 2.0 / 3.0))
		{
			++Calls;
			if (AAshenFloor* Floor = Cast<AAshenFloor>(UGameplayStatics::GetActorOfClass(this, AAshenFloor::StaticClass())))
			{
				for (const double Side : { -1.0, 1.0 })
				{
					FVector At = Monster->GetActorLocation() + Monster->GetActorRightVector() * Side * 240.0;
					At.Z = Floor->GroundAt(At);
					Floor->AddMonster(Race, At);
				}
			}
			FAshenMeter::Of().Word(Over, TEXT("To me!"), FLinearColor(1.f, 0.8f, 0.3f), Clock, 15.f);
		}
		UntilErupt -= DeltaTime;
		if (UntilErupt <= 0.f && Far < 1500.f)
		{
			UntilErupt = bSecond ? 4.5f : 7.f;
			Mark(HeroFeet + Player->GetVelocity() * 0.4, 1.05f, 170.f, 0.9f);
		}
	}
	AAIController* AI = Cast<AAIController>(Monster->GetController());
	if (ChantLeft > 0.f)
	{
		// A spell with time in it: a stun breaks it, and so does a heavy blow.
		if (AI) { AI->StopMovement(); }
		ChantLeft -= DeltaTime;
		if (ChantHP - HP > Most * 0.14)
		{
			ChantLeft = 0.f;
			Stun = FMath::Max(Stun, 0.8f);
			FAshenMeter::Of().Word(Over, TEXT("Broken!"), FLinearColor(0.6f, 0.85f, 1.f), Clock, 14.f);
			return true;
		}
		if (ChantLeft <= 0.f)
		{
			const FVector From = Monster->GetActorLocation() + FVector(0.0, 0.0, 30.0);
			for (const float Aside : { -14.f, 0.f, 14.f })
			{
				AAshenBolt::FireAtPlayer(Monster, From, (Player->GetActorLocation() - From).Rotation() + FRotator(0.f, Aside, 0.f), 1.25f, 1050.f, false, Look.Element);
			}
		}
		return true;
	}
	if (StyleLeft > 0.f)
	{
		StyleLeft -= DeltaTime;
		if (AI) { AI->StopMovement(); }
		return true;
	}
	// The pack takes turns: one of them starts something at a time.
	static double NextTurn = 0.0;
	NextTurn = NextTurn > Clock + 10.0 ? 0.0 : NextTurn;
	UntilStyle -= DeltaTime;
	if (RankNo < 3 || UntilStyle > 0.f || Clock < NextTurn || Far > 900.f || FeatLeft > 0.f || FeatRush > 0.f || HeavyLeft > 0.f || ShotLeft > 0.f || Fear > 0.f || !AshenCombat::IsAlive(Player) || Monster->GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	FHitResult Wall;
	if (GetWorld()->LineTraceSingleByObjectType(Wall, Monster->GetActorLocation(), Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		UntilStyle = 0.7f;
		return false;
	}
	NextTurn = Clock + 2.2;
	UntilStyle = FMath::FRandRange(8.f, 12.f) * (bSecond ? 0.62f : 1.f);
	const float Throw = FMath::FRand();
	if (Throw < 0.34f)
	{
		static const TMap<FName, const TCHAR*> Spells = { { TEXT("Fire"), TEXT("Fire Volley") }, { TEXT("Ice"), TEXT("Frost Volley") }, { TEXT("Lightning"), TEXT("Storm Volley") }, { TEXT("Nature"), TEXT("Venom Volley") }, { TEXT("Shadow"), TEXT("Shadow Volley") }, { TEXT("Death"), TEXT("Grave Volley") }, { TEXT("Water"), TEXT("Tide Volley") }, { TEXT("Earth"), TEXT("Stone Volley") }, { TEXT("Wind"), TEXT("Gale Volley") } };
		const TCHAR* const* Named = Spells.Find(Look.Element);
		ChantName = Named ? *Named : TEXT("Arcane Volley");
		ChantLeft = ChantWhole = 1.8f;
		ChantHP = HP;
		AAshenSigil::Cast(Monster, TEXT("proj"), Look.Element, ChantName, 0, 1.9f, (Player->GetActorLocation() - Monster->GetActorLocation()).Rotation());
	}
	else
	{
		Pattern(RankNo >= 4 && Throw > 0.62f);
	}
	return true;
}
