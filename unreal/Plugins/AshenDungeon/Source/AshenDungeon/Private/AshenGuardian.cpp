#include "AshenGuardian.h"
#include "AshenThreat.h"
#include "AshenUiOptions.h"

#include "AshenCombat.h"
#include "AshenKitComponent.h"
#include "AshenMonster.h"
#include "AshenSave.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// The twelve Guardians and their eleven moves, with Ashen Descent's own timings, places and strengths.

namespace
{
	/** Centimetres to one of Ashen Descent's units, the same as in the raids. */
	constexpr float GuardPx = 3.4f;

	FVector2D Spoke(double Angle, double Length)
	{
		return FVector2D(FMath::Cos(Angle) * Length, FMath::Sin(Angle) * Length);
	}
	double AnyWay() { return FMath::FRand() * UE_DOUBLE_TWO_PI; }

	struct FGuardMove { const TCHAR* Move; const TCHAR* Name; const TCHAR* Tip; bool bAnswer; float Rest; };
	const FGuardMove* GuardMove(FName Move)
	{
		static const FGuardMove All[] = {
			{ TEXT("cleave"), TEXT("Rending Sweep"), TEXT("Get behind it"), false, 0.f },
			{ TEXT("slams"), TEXT("Sundering Steps"), TEXT("Keep moving"), false, 0.f },
			{ TEXT("rings"), TEXT("In, Then Out"), TEXT("Stand close, then get away"), false, 0.f },
			{ TEXT("beams"), TEXT("Turning Spokes"), TEXT("Turn with the spokes"), false, 0.f },
			{ TEXT("mark"), TEXT("Brand"), TEXT("Carry the fire away from the middle"), false, 0.f },
			{ TEXT("charge"), TEXT("Stampede"), TEXT("Sidestep the line"), false, 0.f },
			{ TEXT("pull"), TEXT("Hungering Dark"), TEXT("Run against the pull, then out"), false, 0.f },
			{ TEXT("adds"), TEXT("Call the Guard"), TEXT("Kill the guard before it digs in"), false, 45.f },
			{ TEXT("anchors"), TEXT("Soul Anchors"), TEXT("Break the anchors!"), true, 80.f },
			{ TEXT("doom"), TEXT("Chant of Ruin"), TEXT("Strike hard and break the chant!"), true, 55.f },
			{ TEXT("light"), TEXT("World Goes Dark"), TEXT("Stand in the light!"), true, 38.f } };
		for (const FGuardMove& Each : All)
		{
			if (Move == Each.Move)
			{
				return &Each;
			}
		}
		return nullptr;
	}

	UStaticMesh* GuardRelic(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Relics/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UMaterialInstanceDynamic* GuardPaint(const TCHAR* Name, UObject* Outer)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Materials/%s.%s"), Name, Name));
		return Base ? UMaterialInstanceDynamic::Create(Base, Outer) : nullptr;
	}

	UStaticMeshComponent* GuardPiece(AActor* On, USceneComponent* To, UStaticMesh* Mesh, UMaterialInterface* Paint)
	{
		UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(On);
		Made->SetStaticMesh(Mesh);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(To);
		Made->RegisterComponent();
		if (Paint)
		{
			Made->SetMaterial(0, Paint);
		}
		return Made;
	}
}

const FAshenGuardianDef& FAshenGuardianDef::Of(int32 Floor)
{
	static const TArray<FAshenGuardianDef> All = {
		{ TEXT("orc"), TEXT("Grumthar"), TEXT("the Gatebreaker"), TEXT("Earth"), TEXT("D6A25A"), TEXT("So the gate opens. It will close on you."), { TEXT("cleave"), TEXT("slams"), TEXT("adds") } },
		{ TEXT("spider"), TEXT("Sythra"), TEXT("Queen of Threads"), TEXT("Nature"), TEXT("8BE07C"), TEXT("So many legs have walked in. None walked out."), { TEXT("mark"), TEXT("cleave"), TEXT("adds"), TEXT("rings") } },
		{ TEXT("skeleton"), TEXT("Vael"), TEXT("the Unlit King"), TEXT("Death"), TEXT("7AFFB0"), TEXT("Kneel. You will be easier to bury."), { TEXT("cleave"), TEXT("rings"), TEXT("anchors"), TEXT("doom") } },
		{ TEXT("minotaur"), TEXT("Cinderhorn"), TEXT("Lord of the Maze"), TEXT("Fire"), TEXT("FF7A3A"), TEXT("The maze has no way out. I ate it."), { TEXT("charge"), TEXT("cleave"), TEXT("mark"), TEXT("rings"), TEXT("light") } },
		{ TEXT("wraith"), TEXT("The Drowned Cantor"), TEXT("Voice Below the Tide"), TEXT("Water"), TEXT("6FC0FF"), TEXT("Listen. The water still sings your name."), { TEXT("mark"), TEXT("rings"), TEXT("doom"), TEXT("light"), TEXT("beams") } },
		{ TEXT("cultist"), TEXT("Morvessa"), TEXT("the Blood Abbess"), TEXT("Shadow"), TEXT("E0506A"), TEXT("Your blood remembers me, child."), { TEXT("mark"), TEXT("cleave"), TEXT("anchors"), TEXT("doom"), TEXT("light") } },
		{ TEXT("golem"), TEXT("Ironwake"), TEXT("the Sleepless Engine"), TEXT("Lightning"), TEXT("FFE26A"), TEXT("INTRUDERS: FIVE. CORRECTION: ZERO."), { TEXT("slams"), TEXT("beams"), TEXT("charge"), TEXT("anchors"), TEXT("rings"), TEXT("doom") } },
		{ TEXT("bear"), TEXT("Old Frostmaw"), TEXT("Who Ate the Winter"), TEXT("Ice"), TEXT("A8E6FF"), TEXT("..."), { TEXT("charge"), TEXT("slams"), TEXT("pull"), TEXT("light"), TEXT("rings"), TEXT("adds") } },
		{ TEXT("gobtaur"), TEXT("Kharzul"), TEXT("the Stormhoof"), TEXT("Wind"), TEXT("C8F8E8"), TEXT("Run. I like it better when they run."), { TEXT("charge"), TEXT("beams"), TEXT("mark"), TEXT("pull"), TEXT("light"), TEXT("doom") } },
		{ TEXT("dragon"), TEXT("Azhrakar"), TEXT("the Ashen Wyrm"), TEXT("Fire"), TEXT("FF5A2A"), TEXT("I burned this place once. I kept what was worth keeping."), { TEXT("cleave"), TEXT("slams"), TEXT("beams"), TEXT("light"), TEXT("anchors"), TEXT("rings"), TEXT("doom") } },
		{ TEXT("imp"), TEXT("The Ninth Seal"), TEXT("Unbroken"), TEXT("Arcane"), TEXT("C8A0FF"), TEXT("Eight others held. Then you came to me."), { TEXT("rings"), TEXT("beams"), TEXT("anchors"), TEXT("pull"), TEXT("doom"), TEXT("light"), TEXT("mark") } },
		{ TEXT("wraith"), TEXT("Nihaal"), TEXT("the Last Floor"), TEXT("Shadow"), TEXT("B9A0FF"), TEXT("There is nothing under me. There is nothing after me."), { TEXT("pull"), TEXT("rings"), TEXT("light"), TEXT("beams"), TEXT("anchors"), TEXT("doom"), TEXT("mark"), TEXT("charge") } } };
	return All[(FMath::Max(Floor / 10, 1) - 1) % All.Num()];
}

FString FAshenGuardianDef::NameOn(int32 Floor)
{
	const TCHAR* Risen[] = { TEXT(""), TEXT(" Ascended"), TEXT(" Unbound"), TEXT(" Eternal") };
	return FString(Of(Floor).Name) + Risen[FMath::Clamp((FMath::Max(Floor / 10, 1) - 1) / 12, 0, 3)];
}

AAshenArena::AAshenArena()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

// ---- where things are

FVector UAshenGuardianComponent::World(const FVector2D& Place, float High) const
{
	return Middle + FVector(Place.X * GuardPx, Place.Y * GuardPx, High);
}

FVector2D UAshenGuardianComponent::Local(const FVector& Place) const
{
	return FVector2D((Place.X - Middle.X) / GuardPx, (Place.Y - Middle.Y) / GuardPx);
}

FVector2D UAshenGuardianComponent::HeroAt() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero ? Local(Hero->GetActorLocation()) : FVector2D::ZeroVector;
}

FVector2D UAshenGuardianComponent::HeroGoing() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero ? FVector2D(Hero->GetVelocity()) / GuardPx : FVector2D::ZeroVector;
}

FVector2D UAshenGuardianComponent::BossAt() const
{
	return Local(GetOwner()->GetActorLocation());
}

FVector2D UAshenGuardianComponent::Within(FVector2D Place, float Margin) const
{
	const FVector2D Room = Half / GuardPx - FVector2D(Margin, Margin);
	return FVector2D(FMath::Clamp(Place.X, -Room.X, Room.X), FMath::Clamp(Place.Y, -Room.Y, Room.Y));
}

bool UAshenGuardianComponent::IsClear(const FVector2D& Place, float Radius) const
{
	return !GetWorld()->OverlapAnyTestByObjectType(World(Place, 130.f), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(FMath::Min(Radius * GuardPx, 110.f)));
}

int32 UAshenGuardianComponent::Phases() const
{
	return Tier <= 1 ? 2 : Tier <= 4 ? 3 : Tier <= 8 ? 4 : 5;
}

int32 UAshenGuardianComponent::Known() const
{
	return FMath::Min(Def->Moves.Num(), 2 + Step + (Tier >= 6 ? 1 : 0));
}

bool UAshenGuardianComponent::Able() const
{
	return !bOver && AshenCombat::IsAlive(GetOwner()) && Down <= 0.f;
}

// ---- setting out

void UAshenGuardianComponent::Begin(int32 Floor, const FVector& InMiddle, const FVector2D& InHalf, TSubclassOf<ACharacter> Monsters)
{
	Def = &FAshenGuardianDef::Of(Floor);
	FloorNumber = Floor;
	Tier = FMath::Max(1, Floor / 10);
	Middle = InMiddle;
	Half = InHalf;
	MonsterClass = Monsters;
	// As hard as the player has asked the raids to be, and harder for each who comes along.
	const int32 Hard = AshenUi::Choices().Raids;
	Power = (1.15f + 0.05f * Tier) * (Hard <= 0 ? 0.72f : Hard == 1 ? 1.f : 1.3f) * AshenThreat::CompanyHarm(this);
	if (UAshenMonsterComponent* Look = GetOwner()->FindComponentByClass<UAshenMonsterComponent>())
	{
		Look->bHeld = true;
		Look->bNameless = true;
	}
	// The great bar at the top of the screen says it all.
	TInlineComponentArray<USceneComponent*> Pieces(GetOwner());
	for (USceneComponent* Piece : Pieces)
	{
		if (Piece->GetClass()->GetName() == TEXT("WidgetComponent"))
		{
			Piece->SetHiddenInGame(true);
		}
	}
	SetStage();
}

void UAshenGuardianComponent::SetStage()
{
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Stage = GetWorld()->SpawnActor<AAshenArena>(Middle, FRotator::ZeroRotator, How);
	if (!Stage)
	{
		return;
	}
	USceneComponent* Root = Stage->GetRootComponent();
	auto Discs = [&](const FLinearColor& Colour)
	{
		UInstancedStaticMeshComponent* Made = NewObject<UInstancedStaticMeshComponent>(Stage);
		Made->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Made->SetNumCustomDataFloats(1);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		Made->SetupAttachment(Root);
		Made->RegisterComponent();
		if (UMaterialInstanceDynamic* Own = GuardPaint(TEXT("M_RaidZone"), Made))
		{
			Own->SetVectorParameterValue(TEXT("Colour"), Colour);
			Made->SetMaterial(0, Own);
		}
		return Made;
	};
	Danger = Discs(FLinearColor(1.f, 0.09f, 0.03f));
	Haven = Discs(FLinearColor(1.f, 0.72f, 0.22f));

	Dark = NewObject<UPostProcessComponent>(Stage);
	Dark->bUnbound = true;
	Dark->Priority = 20.f;
	Dark->BlendWeight = 0.f;
	Dark->Settings.bOverride_ColorGain = true;
	Dark->Settings.ColorGain = FVector4(0.13, 0.13, 0.2, 1.0);
	Dark->Settings.bOverride_ColorSaturation = true;
	Dark->Settings.ColorSaturation = FVector4(0.75, 0.75, 0.75, 1.0);
	Dark->Settings.bOverride_VignetteIntensity = true;
	Dark->Settings.VignetteIntensity = 0.9f;
	Dark->SetupAttachment(Root);
	Dark->RegisterComponent();

	auto Light = [&](const FLinearColor& Colour, float Far)
	{
		UPointLightComponent* Made = NewObject<UPointLightComponent>(Stage);
		Made->SetupAttachment(Root);
		Made->SetMobility(EComponentMobility::Movable);
		Made->IntensityUnits = ELightUnits::Candelas;
		Made->Intensity = 0.f;
		Made->AttenuationRadius = Far;
		Made->LightColor = Colour.ToFColor(true);
		Made->SourceRadius = 40.f;
		Made->CastShadows = false;
		Made->RegisterComponent();
		return Made;
	};
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UMaterialInstanceDynamic* Gold = GuardPaint(TEXT("M_SaveBeam"), Stage);
		if (Gold)
		{
			Gold->SetVectorParameterValue(TEXT("Col"), FLinearColor(1.f, 0.7f, 0.25f));
			Gold->SetScalarParameterValue(TEXT("High"), 1100.f);
			Gold->SetScalarParameterValue(TEXT("Power"), 0.f);
		}
		UStaticMeshComponent* Shaft = GuardPiece(Stage, Root, LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), Gold);
		Shaft->SetVisibility(false);
		Shafts.Add(Shaft);
		Lights.Add(Light(FLinearColor(1.f, 0.75f, 0.35f), 900.f));
	}
	Chant = Light(FLinearColor(FColor::FromHex(Def->Colour)), 1800.f);
}

void UAshenGuardianComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (const FAnchor& Each : Anchors)
	{
		if (Each.Who.IsValid())
		{
			Each.Who->Destroy();
		}
	}
	Anchors.Reset();
	if (IsValid(Stage))
	{
		Stage->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

// ---- small things every move needs

void UAshenGuardianComponent::Zone(const FVector2D& Place, float After, float Radius, float Hurt)
{
	const FVector2D Room = Half / GuardPx;
	// Nothing is marked inside the walls.
	if (FMath::Abs(Place.X) < Room.X + Radius * 0.6 && FMath::Abs(Place.Y) < Room.Y + Radius * 0.6)
	{
		Zones.Add({ Place, After, After, Radius, Hurt });
	}
}

void UAshenGuardianComponent::Boom(const FVector2D& Place, float Radius)
{
	const FAshenLook Look = FAshenLook::Of(Def->Element);
	AAshenSparks::Play(GetWorld(), World(Place, 30.f), EAshenSpell::Nova, FMath::Min(Radius, 420.f) * GuardPx, 0.f, nullptr, &Look);
}

void UAshenGuardianComponent::Tell(const FString& Message, float Seconds) const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (const UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->Tell(Message, Seconds);
	}
}

void UAshenGuardianComponent::Card(const FString& Heading, const FString& Under) const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (UAshenKitComponent* Kit = Hero ? Hero->FindComponentByClass<UAshenKitComponent>() : nullptr)
	{
		Kit->ShowCard(Heading, Under);
	}
}

float UAshenGuardianComponent::OwnForce() const
{
	// Every blow is multiplied by its striker's strength on the way in; these are reckoned as shares already.
	const UAshenMonsterComponent* Look = GetOwner()->FindComponentByClass<UAshenMonsterComponent>();
	return Look ? FMath::Max(Look->DamageScale, 0.1f) : 1.f;
}

void UAshenGuardianComponent::Share(float Part)
{
	// A blow worth a share of the hero's own health, whatever they wear.
	APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const UAshenGame* Game = UAshenGame::Get(this);
	if (Hero && Game)
	{
		const float Armor = FMath::Min(const_cast<UAshenGame*>(Game)->Totals().Armor, 75.f) / 100.f;
		AshenCombat::Hurt(Hero, AshenCombat::GetNumber(Hero, TEXT("Max HP"), 10.0) * Part / (1.f - Armor) / OwnForce(), GetOwner());
	}
}

void UAshenGuardianComponent::Stagger(float Amount)
{
	if (Down <= 0.f)
	{
		Reeling = FMath::Min(100.f, Reeling + Amount);
	}
}

void UAshenGuardianComponent::Clear()
{
	Zones.Reset();
	Safe.Reset();
	Coming.Reset();
	Casting = NAME_None;
	Pull = 0.f;
	DashFor = -1.f;
}

void UAshenGuardianComponent::Fall(float Seconds, const FString& Words)
{
	Clear();
	Down = Seconds;
	Reeling = 100.f;
	if (UAshenMonsterComponent* Look = GetOwner()->FindComponentByClass<UAshenMonsterComponent>())
	{
		Look->Vulnerable = Seconds;
		Look->VulnerableBy = 0.3f;
	}
	Boom(BossAt(), 170);
	AshenVoice::Play(this, TEXT("fall"));
	Tell(FString::Printf(TEXT("%s  %s is down: everything you have!"), *Words, Def->Name), 3.5f);
}

int32 UAshenGuardianComponent::LivingAnchors() const
{
	int32 Count = 0;
	for (const FAnchor& Each : Anchors)
	{
		Count += AshenCombat::IsAlive(Each.Who.Get()) ? 1 : 0;
	}
	return Count;
}

TArray<AActor*> UAshenGuardianComponent::GetAnchors() const
{
	TArray<AActor*> Out;
	for (const FAnchor& Each : Anchors)
	{
		if (AshenCombat::IsAlive(Each.Who.Get()))
		{
			Out.Add(Each.Who.Get());
		}
	}
	return Out;
}

void UAshenGuardianComponent::DropAnchors()
{
	ACharacter* Boss = Cast<ACharacter>(GetOwner());
	const int32 Count = 3 + (Tier >= 8 ? 1 : 0);
	const double Most = AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0), First = AnyWay();
	const FLinearColor Colour(FColor::FromHex(Def->Colour));
	for (int32 Index = 0; Index < Count && MonsterClass && Stage; ++Index)
	{
		FVector2D Place = FVector2D::ZeroVector;
		for (int32 Try = 0; Try < 14; ++Try)
		{
			const double Angle = First + Index * UE_DOUBLE_TWO_PI / Count + Try * 0.14 * (Try % 2 ? 1 : -1);
			Place = Within(FVector2D(FMath::Cos(Angle) * 330.0, FMath::Sin(Angle) * 300.0), 55);
			if (IsClear(Place, 30))
			{
				break;
			}
		}
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACharacter* One = GetWorld()->SpawnActor<ACharacter>(MonsterClass, FTransform(World(Place, 98.f)), How);
		if (!One)
		{
			continue;
		}
		const double Health = FMath::Max(4.0, FMath::RoundToDouble(Most * 0.018));
		AshenCombat::SetNumber(One, TEXT("Max HP"), Health);
		AshenCombat::SetNumber(One, TEXT("Current HP"), Health);
		One->Tags.Add(TEXT("AshenHeavy"));
		One->GetCharacterMovement()->DisableMovement();
		TInlineComponentArray<USceneComponent*> Pieces(One);
		for (USceneComponent* Piece : Pieces)
		{
			if (Piece != One->GetRootComponent())
			{
				Piece->SetVisibility(false);
			}
		}
		UAshenMonsterComponent* Look = NewObject<UAshenMonsterComponent>(One);
		Look->bHeld = true;
		Look->RegisterComponent();
		Look->DisplayName = TEXT("Soul Anchor");
		Look->Race = TEXT("anchor");
		Look->Role = TEXT("grunt");

		// A crystal that hangs over the floor with splinters about it, tied to its master by a thread of light.
		FAnchor& Anchor = Anchors.AddDefaulted_GetRef();
		Anchor.Who = One;
		UMaterialInstanceDynamic* Gem = GuardPaint(TEXT("M_Relic"), One);
		if (Gem)
		{
			Gem->SetVectorParameterValue(TEXT("Gem"), Colour);
			Gem->SetVectorParameterValue(TEXT("Rune"), Colour);
			Gem->SetScalarParameterValue(TEXT("GemPower"), 3.2f);
			Gem->SetScalarParameterValue(TEXT("Power"), 6.f);
			Gem->SetScalarParameterValue(TEXT("Loose"), 1.f);
			Gem->SetScalarParameterValue(TEXT("Moss"), 0.f);
		}
		Anchor.Crystal = GuardPiece(One, One->GetRootComponent(), GuardRelic(TEXT("portal_crystal")), Gem);
		Anchor.Crystal->SetRelativeScale3D(FVector(1.9, 1.9, 2.5));
		Anchor.Crystal->SetCastShadow(true);
		for (const TCHAR* Name : { TEXT("portal_shard0"), TEXT("portal_shard1"), TEXT("portal_shard2") })
		{
			Anchor.Shards.Add(GuardPiece(One, One->GetRootComponent(), GuardRelic(Name), Gem));
		}
		UMaterialInstanceDynamic* Thread = GuardPaint(TEXT("M_AshenGlow"), Stage);
		if (Thread)
		{
			Thread->SetVectorParameterValue(TEXT("BaseColorFactor"), Colour);
			Thread->SetVectorParameterValue(TEXT("EmissiveFactor"), Colour);
			Thread->SetScalarParameterValue(TEXT("Power"), 5.f);
		}
		Anchor.Tether = GuardPiece(Stage, Stage->GetRootComponent(), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")), Thread);
		Boom(Place, 45);
	}
}

// ---- the moves

float UAshenGuardianComponent::StartMove(FName Move)
{
	ACharacter* Boss = Cast<ACharacter>(GetOwner());
	const FVector2D Hero = HeroAt(), At = BossAt();
	const double Toward = FMath::Atan2(Hero.Y - At.Y, Hero.X - At.X);
	const float Bulk = FMath::Max(Boss->GetSimpleCollisionRadius() / GuardPx, 20.f);
	if (Move != TEXT("anchors"))
	{
		Boss->SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(Toward), 0.f));
	}
	if (UAshenMonsterComponent* Look = Boss->FindComponentByClass<UAshenMonsterComponent>())
	{
		Look->Strike();
	}

	if (Move == TEXT("cleave"))
	{
		for (int32 I = -3; I <= 3; ++I)
		{
			for (int32 J = 0; J < 4; ++J)
			{
				Zone(At + Spoke(Toward + I * .27, Bulk + 18 + J * 54), 1.35f, 34 + J * 4, 1.7f);
			}
		}
		return 1.5f;
	}
	if (Move == TEXT("slams"))
	{
		const int32 Count = 3 + FMath::Min(3, Step);
		for (int32 K = 0; K < Count; ++K)
		{
			Later(K * .75f, [this] { if (Able()) Zone(HeroAt() + HeroGoing() * .35, .95f, 62, 1.6f); });
		}
		return Count * .75f + .5f;
	}
	if (Move == TEXT("rings"))
	{
		const float Reach[] = { 150, 232, 316 }, Wide[] = { 46, 48, 50 };
		const int32 Many[] = { 12, 18, 24 };
		for (int32 Ring = 0; Ring < 3; ++Ring)
		{
			for (int32 I = 0; I < Many[Ring]; ++I)
			{
				Zone(At + Spoke(I * UE_DOUBLE_TWO_PI / Many[Ring], Reach[Ring]), 1.6f, Wide[Ring], 2.f);
			}
		}
		Zone(At, 2.95f, 138, 2.4f);
		if (Step >= 2)
		{
			Later(2.f, [this] { if (Able()) Zone(HeroAt(), 1.5f, 48, 1.5f); });
		}
		return 3.1f;
	}
	if (Move == TEXT("beams"))
	{
		const int32 Arms = Step >= 3 ? 4 : 3, Beats = 9;
		const double Way = FMath::RandBool() ? 1.0 : -1.0, First = AnyWay();
		for (int32 K = 0; K < Beats; ++K)
		{
			Later(K * .42f, [this, K, Arms, Way, First, Bulk]
			{
				for (int32 Arm = 0; Able() && Arm < Arms; ++Arm)
				{
					const double Angle = First + Arm * UE_DOUBLE_TWO_PI / Arms + Way * K * .3;
					for (int32 J = 0; J < 6; ++J)
					{
						Zone(BossAt() + Spoke(Angle, Bulk + 30 + J * 66), .95f, 37, 1.5f);
					}
				}
			});
		}
		return Beats * .42f + .9f;
	}
	if (Move == TEXT("mark"))
	{
		Tell(TEXT("You are BRANDED: carry the fire away from the middle"), 3.f);
		for (int32 K = 0; K < 3; ++K)
		{
			Later(.9f + K * .9f, [this]
			{
				if (!Able())
				{
					return;
				}
				// Where it drops, it burns on.
				const FVector2D Place = HeroAt();
				const int32 Lasts = 9 + Step * 2;
				for (int32 J = 0; J < Lasts; ++J)
				{
					Later(J * 1.25f, [this, Place, J] { if (Able()) Zone(Place, 1.2f, 50, J ? 1.f : 1.5f); });
				}
			});
		}
		return 3.2f;
	}
	if (Move == TEXT("charge"))
	{
		const int32 Count = 2 + (Step >= 2 ? 1 : 0);
		for (int32 K = 0; K < Count; ++K)
		{
			Later(K * 1.7f, [this]
			{
				if (!Able())
				{
					return;
				}
				const FVector2D From = BossAt(), To = HeroAt() - From;
				const double Angle = FMath::Atan2(To.Y, To.X), Far = FMath::Min(620.0, To.Size() + 190.0);
				GetOwner()->SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f));
				for (int32 J = 1; J * 58 <= Far; ++J)
				{
					Zone(From + Spoke(Angle, J * 58.0), .95f, 46, 2.1f);
				}
				const FVector2D End = Within(From + Spoke(Angle, Far), 40);
				Later(.9f, [this, From, End]
				{
					if (Able() && Casting == TEXT("charge"))
					{
						DashFrom = From;
						DashTo = End;
						DashFor = 0.f;
						AshenVoice::PlayAt(this, TEXT("swing_heavy"), GetOwner()->GetActorLocation(), 1.2f);
					}
				});
			});
		}
		return Count * 1.7f + .3f;
	}
	if (Move == TEXT("pull"))
	{
		Pull = 2.4f;
		Zone(At, 3.5f, 215, 2.6f);
		return 3.7f;
	}
	if (Move == TEXT("adds"))
	{
		if (CallGuard)
		{
			const FName Race(Def->Race);
			CallGuard(Race == TEXT("dragon") || Race == TEXT("golem") ? FName(TEXT("imp")) : Race, 2 + FMath::Min(3, FMath::DivideAndRoundUp(Tier, 3)));
		}
		return 1.4f;
	}
	if (Move == TEXT("anchors"))
	{
		DropAnchors();
		return 26.f;
	}
	if (Move == TEXT("doom"))
	{
		ChantHP = AshenCombat::GetNumber(Boss, TEXT("Current HP"));
		ChantStuns = Broken = 0.f;
		return 11.f - FMath::Min(2.5f, Tier * .2f);
	}
	if (Move == TEXT("light"))
	{
		const int32 Count = Step >= 3 ? 1 : 2;
		const double Angle = AnyWay();
		for (int32 I = 0; I < Count; ++I)
		{
			FVector2D Place = FVector2D::ZeroVector;
			for (int32 Try = 0; Try < 16; ++Try)
			{
				Place = Within(Hero + Spoke(Angle + I * UE_DOUBLE_PI + Try * .4, 170 + FMath::FRand() * 110), 80);
				if (IsClear(Place, 45) && FVector2D::Distance(Place, Hero) > 90.0)
				{
					break;
				}
			}
			Safe.Add({ Place, 62.f });
		}
		return 5.2f - FMath::Min(1.4f, Tier * .12f);
	}
	return 1.f;
}

bool UAshenGuardianComponent::WatchMove(float DeltaTime)
{
	const double Now = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")), Most = FMath::Max(AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), 1.0), 1.0);
	if (Casting == TEXT("doom"))
	{
		// The chant breaks at a set share of its health in damage, or on stuns.
		Broken = FMath::Clamp((ChantHP - Now) / (Most * (.032 + .0012 * Tier)) + ChantStuns, 0.0, 1.0);
		if (Broken >= 1.f)
		{
			Fall(5.f, TEXT("Chant broken!"));
			return true;
		}
	}
	else if (Casting == TEXT("anchors"))
	{
		const int32 Left = LivingAnchors();
		if (Left == 0)
		{
			Casting = NAME_None;
			Gap = FMath::Max(Gap, 2.5f);
			Stagger(35.f);
			Tell(TEXT("The anchors break!"), 2.5f);
			AshenVoice::Play(this, TEXT("fall"), 0.7f);
			return true;
		}
		// They feed it while they stand.
		AshenCombat::SetNumber(GetOwner(), TEXT("Current HP"), FMath::Min(Most, Now + Most * .0022 * Left * DeltaTime));
	}
	return false;
}

void UAshenGuardianComponent::EndMove(FName Move)
{
	const double Most = AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), 1.0);
	if (Move == TEXT("light"))
	{
		const TArray<FSafe> Places = Safe;
		Safe.Reset();
		Boom(BossAt(), 420);
		AshenVoice::Play(this, TEXT("boom"));
		if (Places.ContainsByPredicate([this](const FSafe& Each) { return FVector2D::Distance(Each.At, HeroAt()) < Each.Radius + 8; }))
		{
			Tell(TEXT("Safe in the light"), 2.f);
		}
		else
		{
			Tell(TEXT("The dark closes on you."), 3.f);
			Share(FMath::Min(.95f, .6f + .03f * Tier) * .9f);
		}
	}
	else if (Move == TEXT("doom"))
	{
		Boom(BossAt(), 420);
		AshenVoice::Play(this, TEXT("boom"));
		Tell(TEXT("The chant is finished."), 3.f);
		Share(FMath::Min(.9f, .55f + .03f * Tier));
	}
	else if (Move == TEXT("anchors"))
	{
		const int32 Left = LivingAnchors();
		for (const FAnchor& Each : Anchors)
		{
			if (Each.Who.IsValid())
			{
				Boom(Local(Each.Who->GetActorLocation()), 60);
				Each.Who->Destroy();
			}
		}
		if (Left)
		{
			Boom(BossAt(), 420);
			AshenVoice::Play(this, TEXT("boom"));
			Tell(FString::Printf(TEXT("%s drinks the anchors dry!"), Def->Name), 3.5f);
			AshenCombat::SetNumber(GetOwner(), TEXT("Current HP"), FMath::Min(Most, AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")) + Most * .03 * Left));
			SeenHP = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP"));
			Share(FMath::Min(.2f + .14f * Left, .9f));
		}
	}
}

void UAshenGuardianComponent::LandZones(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const FVector2D Stands = HeroAt();
	const bool bRolling = AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0;
	const FAshenLook Colour = FAshenLook::Of(Def->Element);
	float Worst = 0.f;
	int32 Shown = 0;
	for (int32 Index = Zones.Num() - 1; Index >= 0; --Index)
	{
		FZone& Each = Zones[Index];
		Each.Left -= DeltaTime;
		if (Each.Left > 0.f)
		{
			continue;
		}
		if (FVector2D::Distance(Stands, Each.At) < Each.Radius + 5.0 && !bRolling)
		{
			Worst = FMath::Max(Worst, Each.Hurt);
		}
		if (Shown++ < 5)
		{
			AAshenSparks::Play(GetWorld(), World(Each.At, 20.f), EAshenSpell::Nova, Each.Radius * GuardPx, 0.f, nullptr, &Colour);
			AshenVoice::PlayAt(this, FString(TEXT("land_")) + Def->Element, World(Each.At), 0.6f);
		}
		Zones.RemoveAtSwap(Index);
	}
	if (Worst > 0.f && Hero)
	{
		// One blow however many circles meet under them; heavier for whoever came too soon, and never a full life at once.
		UAshenGame* Game = UAshenGame::Get(this);
		const float Behind = Game ? FMath::Clamp(1.f + 0.02f * (FloorNumber * 1.1f - Game->Hero().Level), 0.7f, 2.f) : 1.f;
		const float Armor = Game ? FMath::Min(Game->Totals().Armor, 75.f) / 100.f : 0.f;
		const float Part = FMath::Min(0.115f * Worst * Power * Behind * (bBerserk ? 2.f : 1.f), bBerserk ? 1.f : 0.85f);
		AshenCombat::Hurt(Hero, AshenCombat::GetNumber(Hero, TEXT("Max HP"), 10.0) * Part / (1.f - Armor * 0.6f) / OwnForce(), GetOwner());
	}
}

// ---- the fight

void UAshenGuardianComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Its own fight takes the place of a plain boss's.
	UActorComponent::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ACharacter* Boss = Cast<ACharacter>(GetOwner());
	ACharacter* Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	UAshenMonsterComponent* Look = Boss ? Boss->FindComponentByClass<UAshenMonsterComponent>() : nullptr;
	if (!Def || !Look || !Hero)
	{
		return;
	}
	Time += DeltaTime;
	if (!AshenCombat::IsAlive(Boss))
	{
		if (!bOver)
		{
			bOver = true;
			Clear();
			for (const FAnchor& Each : Anchors)
			{
				if (Each.Who.IsValid())
				{
					Each.Who->Destroy();
				}
			}
			for (int32 K = 0; K < 4; ++K)
			{
				Boom(BossAt() + FVector2D(FMath::FRandRange(-50.f, 50.f), FMath::FRandRange(-40.f, 40.f)), 60.f + K * 40.f);
			}
			AshenVoice::Play(this, TEXT("master"));
			Card(FAshenGuardianDef::NameOn(FloorNumber), TEXT("has fallen"));
		}
		Draw(DeltaTime);
		return;
	}
	const UAshenKitComponent* Kit = Hero->FindComponentByClass<UAshenKitComponent>();
	if (!bSized && Kit)
	{
		// Health for a long fight at the hero's own pace.
		bSized = true;
		const double Health = FMath::Max(AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0) * 0.6, FMath::RoundToDouble(Kit->Pace() * FMath::Min(420.f, 190.f + 20.f * Tier) * AshenThreat::CompanyHealth(this)));
		AshenCombat::SetNumber(Boss, TEXT("Max HP"), Health);
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), Health);
		SeenHP = Health;
	}
	const double Now = AshenCombat::GetNumber(Boss, TEXT("Current HP")), Most = FMath::Max(AshenCombat::GetNumber(Boss, TEXT("Max HP"), 1.0), 1.0);
	const double Far = FVector2D::Distance(HeroAt(), BossAt());
	const FVector2D Room = Half / GuardPx, Stands = HeroAt();
	if (!bAwake)
	{
		Look->bHeld = true;
		if (Now < SeenHP || (Far < 520.0 && FMath::Abs(Stands.X) < Room.X && FMath::Abs(Stands.Y) < Room.Y))
		{
			bAwake = true;
			Gap = 3.2f;
			AshenVoice::Play(this, TEXT("danger"));
			Card(FAshenGuardianDef::NameOn(FloorNumber), FString::Printf(TEXT("%s, Guardian of floor %d"), Def->Title, FloorNumber));
			Tell(FString::Printf(TEXT("\"%s\""), Def->Says), 6.f);
		}
		return;
	}
	FightFor += DeltaTime;
	for (FLater& Each : Coming)
	{
		Each.In -= DeltaTime;
	}
	for (int32 Index = 0; Index < Coming.Num();)
	{
		if (Coming[Index].In <= 0.f)
		{
			const TFunction<void()> Do = MoveTemp(Coming[Index].Do);
			Coming.RemoveAt(Index);
			Do();
		}
		else
		{
			++Index;
		}
	}
	LandZones(DeltaTime);

	// It cannot be stunned or rooted: such things go into its stagger instead.
	if (Look->Stun > 0.f)
	{
		Stagger(3.f + Look->Stun * 5.f);
		ChantStuns += Casting == TEXT("doom") ? .05f + Look->Stun * .06f : 0.f;
		Look->Stun = 0.f;
	}
	if (Look->Root > 0.f)
	{
		Stagger(4.f);
		Look->Root = 0.f;
	}
	Look->Fear = 0.f;
	if (Now < SeenHP)
	{
		Stagger((SeenHP - Now) / Most * 170.f);
	}
	SeenHP = Now;
	// Its anchors shield it.
	if (LivingAnchors() > 0)
	{
		Look->Vulnerable = 0.2f;
		Look->VulnerableBy = -.88f;
	}
	else if (Look->VulnerableBy < 0.f)
	{
		Look->Vulnerable = Look->VulnerableBy = 0.f;
	}
	// Leave the hall, and it heals.
	Alone = AshenCombat::IsAlive(Hero) && Far < 1150.0 && FMath::Abs(Stands.X) < Room.X + 90 && FMath::Abs(Stands.Y) < Room.Y + 90 ? 0.f : Alone + DeltaTime;
	if (Alone > 4.f && Now < Most)
	{
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Min(Most, Now + Most * .05 * DeltaTime));
		SeenHP = AshenCombat::GetNumber(Boss, TEXT("Current HP"));
	}
	Look->bHeld = Down > 0.f || Turning > 0.f || Alone > 1.5f || (!Casting.IsNone() && Casting != TEXT("anchors"));
	Draw(DeltaTime);

	const FGuardMove* Words = GuardMove(Casting);
	if (Down > 0.f)
	{
		Down -= DeltaTime;
		Reeling = FMath::Max(0.f, Down / 6.f * 100.f);
		if (Down <= 0.f)
		{
			Down = Reeling = 0.f;
			Gap = 1.6f;
		}
		return;
	}
	if (Reeling >= 100.f && Turning <= 0.f && !(Words && Words->bAnswer))
	{
		Fall(6.f, TEXT("Staggered!"));
		return;
	}
	if (Turning > 0.f)
	{
		Turning -= DeltaTime;
		return;
	}
	if (Alone > 1.5f)
	{
		return;
	}
	// Each phase opens with whatever is new.
	const double Next = 1.0 - (Step + 1.0) / Phases();
	if (Step < Phases() - 1 && Now <= Most * Next && !(Words && Words->bAnswer))
	{
		AshenCombat::SetNumber(Boss, TEXT("Current HP"), FMath::Max(Now, Most * (Next - .01)));
		SeenHP = AshenCombat::GetNumber(Boss, TEXT("Current HP"));
		++Step;
		Clear();
		Turning = 2.f;
		Power *= 1.08f;
		Gap = 1.2f;
		NextMove = Known() - 1;
		const FGuardMove* New = GuardMove(Def->Moves[NextMove]);
		Tell(FString::Printf(TEXT("%s: phase %d of %d. New: %s."), Def->Name, Step + 1, Phases(), New ? New->Name : TEXT("")), 3.5f);
		Boom(BossAt(), 200);
		AshenVoice::Play(this, TEXT("danger"));
		return;
	}
	if (!bBerserk && FightFor > FMath::Min(360.f, 150.f + 16.f * Tier) * 1.9f)
	{
		bBerserk = true;
		Boss->GetCharacterMovement()->MaxWalkSpeed *= 1.25f;
		Tell(FString(Def->Name) + TEXT(" goes BERSERK. End it now!"), 5.f);
		Boom(BossAt(), 300);
		AshenVoice::Play(this, TEXT("danger"));
	}

	if (Pull > 0.f)
	{
		Pull -= DeltaTime;
		const float Stride = FMath::Max(Hero->GetCharacterMovement()->MaxWalkSpeed, 300.f);
		if (Far > 40.0)
		{
			Hero->AddActorWorldOffset(FVector((BossAt() - Stands).GetSafeNormal(), 0.0) * Stride * FMath::Min(.62f, .45f + .02f * Tier) * DeltaTime, true);
		}
	}
	if (DashFor >= 0.f)
	{
		DashFor += DeltaTime;
		const float U = FMath::Min(1.f, DashFor / .42f);
		const FVector2D At = FMath::Lerp(DashFrom, DashTo, static_cast<double>(U));
		Boss->SetActorLocation(FVector(World(At).X, World(At).Y, Boss->GetActorLocation().Z), true);
		if (U >= 1.f)
		{
			DashFor = -1.f;
			Boom(BossAt(), 70);
		}
	}

	if (!Casting.IsNone())
	{
		CastFor += DeltaTime;
		if (WatchMove(DeltaTime))
		{
			return;
		}
		if (CastFor >= CastTime)
		{
			const FName Done = Casting;
			Casting = NAME_None;
			Gap = FMath::Max(1.3f, (4.4f - .45f * Step - .08f * Tier) * (AshenUi::Choices().Raids <= 0 ? 1.f : AshenUi::Choices().Raids == 1 ? .72f : .56f));
			EndMove(Done);
		}
		return;
	}
	Gap -= DeltaTime;
	if (Gap <= 0.f && AshenCombat::IsAlive(Hero))
	{
		const int32 Many = Known();
		FName Move = Def->Moves[NextMove++ % Many];
		// The answered ones need time between them.
		auto Resting = [this](FName Each)
		{
			const FGuardMove* Its = GuardMove(Each);
			return Its && Its->Rest > FightFor - (LastUsed.Contains(Each) ? LastUsed[Each] : -999.f);
		};
		for (int32 Try = 0; Try < Many && Resting(Move); ++Try)
		{
			Move = Def->Moves[NextMove++ % Many];
		}
		LastUsed.Add(Move, FightFor);
		Casting = Move;
		CastFor = 0.f;
		CastTime = StartMove(Move);
		if (const FGuardMove* Said = GuardMove(Move); Said && Said->bAnswer)
		{
			AshenVoice::Play(this, TEXT("danger"), 0.8f);
			Tell(FString(Said->Name) + TEXT(": ") + Said->Tip, 3.5f);
		}
	}
}

// ---- what is seen of it

void UAshenGuardianComponent::Draw(float DeltaTime)
{
	if (!IsValid(Stage) || !Danger || !Haven)
	{
		return;
	}
	Danger->ClearInstances();
	Haven->ClearInstances();
	auto Lay = [this](UInstancedStaticMeshComponent* On, const FVector2D& Place, float Radius, float Done, float High)
	{
		const int32 Index = On->AddInstance(FTransform(FQuat::Identity, World(Place, High), FVector(Radius * GuardPx / 50.f, Radius * GuardPx / 50.f, 1.f)), true);
		On->SetCustomDataValue(Index, 0, Done, false);
	};
	for (int32 Index = 0; Index < Zones.Num() && !bOver; ++Index)
	{
		const FZone& Each = Zones[Index];
		Lay(Danger, Each.At, Each.Radius, 1.f - Each.Left / FMath::Max(Each.Total, .01f), 5.f + (Index % 7) * .35f);
	}
	for (const FSafe& Each : Safe)
	{
		Lay(Haven, Each.At, Each.Radius, CastFor / CastTime, 8.f);
	}
	Danger->MarkRenderStateDirty();
	Haven->MarkRenderStateDirty();

	// The dark, and the light in it.
	Dim = FMath::FInterpTo(Dim, Casting == TEXT("light") ? 1.f : 0.f, DeltaTime, Casting == TEXT("light") ? 3.5f : 6.f);
	Dark->BlendWeight = Dim;
	for (int32 Index = 0; Index < Shafts.Num(); ++Index)
	{
		const bool bOn = Safe.IsValidIndex(Index);
		Shafts[Index]->SetVisibility(bOn);
		Lights[Index]->SetIntensity(bOn ? 70.f * Dim : 0.f);
		if (bOn)
		{
			const float Wide = Safe[Index].Radius * GuardPx / 50.f;
			Shafts[Index]->SetWorldLocationAndRotation(World(Safe[Index].At, 550.f), FRotator::ZeroRotator);
			Shafts[Index]->SetWorldScale3D(FVector(Wide * 0.9, Wide * 0.9, 11.0));
			Lights[Index]->SetWorldLocation(World(Safe[Index].At, 230.f));
			if (UMaterialInstanceDynamic* Gold = Cast<UMaterialInstanceDynamic>(Shafts[Index]->GetMaterial(0)))
			{
				Gold->SetScalarParameterValue(TEXT("Power"), 0.55f * Dim);
			}
		}
	}
	// The chant gathers over its head.
	const FVector Head = GetOwner()->GetActorLocation() + FVector(0.0, 0.0, GetOwner()->GetSimpleCollisionHalfHeight() + 60.f);
	const bool bChant = Casting == TEXT("doom");
	Chant->SetWorldLocation(Head);
	Chant->SetIntensity(bChant ? (30.f + 260.f * CastFor / CastTime) * (1.f + .2f * FMath::Sin(Time * 9.f)) * (1.f - .6f * Broken) : 0.f);
	UntilSign -= DeltaTime;
	if (UntilSign <= 0.f && !bOver)
	{
		UntilSign = .4f;
		const FAshenLook Colour = FAshenLook::Of(Def->Element), Holy = FAshenLook::Of(TEXT("Holy"));
		if (bChant)
		{
			AAshenSparks::Play(GetWorld(), World(BossAt(), 20.f), EAshenSpell::Rise, 260.f, .7f, nullptr, &Colour);
		}
		if (Pull > 0.f)
		{
			AAshenSparks::Play(GetWorld(), World(BossAt(), 60.f), EAshenSpell::Nova, 215.f * GuardPx, 0.f, nullptr, &Colour);
		}
		if (Down > 0.f)
		{
			AAshenSparks::Play(GetWorld(), Head, EAshenSpell::HitSpark, 90.f);
		}
		for (const FSafe& Each : Safe)
		{
			AAshenSparks::Play(GetWorld(), World(Each.At, 20.f), EAshenSpell::Rise, Each.Radius * .8f * GuardPx, .6f, nullptr, &Holy);
		}
	}
	// Anchors turn, and their threads run to their master.
	for (int32 Index = Anchors.Num() - 1; Index >= 0; --Index)
	{
		FAnchor& Each = Anchors[Index];
		if (!AshenCombat::IsAlive(Each.Who.Get()))
		{
			if (Each.Who.IsValid())
			{
				Boom(Local(Each.Who->GetActorLocation()), 60);
				Each.Who->Destroy();
			}
			if (Each.Tether.IsValid())
			{
				Each.Tether->DestroyComponent();
			}
			Anchors.RemoveAt(Index);
			continue;
		}
		const float Bob = 10.f * FMath::Sin(Time * 2.f + Index);
		if (Each.Crystal.IsValid())
		{
			Each.Crystal->SetRelativeLocationAndRotation(FVector(0.0, 0.0, 14.f + Bob), FRotator(0.f, Time * 40.f, 0.f));
		}
		for (int32 K = 0; K < Each.Shards.Num(); ++K)
		{
			if (Each.Shards[K].IsValid())
			{
				const float Angle = Time * 1.2f + K * UE_TWO_PI / 3.f;
				Each.Shards[K]->SetRelativeLocationAndRotation(FVector(FMath::Cos(Angle) * 85.f, FMath::Sin(Angle) * 85.f, 10.f + 22.f * FMath::Sin(Time * 2.f + K)), FRotator(0.f, Time * 90.f + K * 120.f, 20.f));
			}
		}
		if (Each.Tether.IsValid())
		{
			const FVector A = Each.Who->GetActorLocation() + FVector(0.0, 0.0, 20.f + Bob), B = GetOwner()->GetActorLocation() + FVector(0.0, 0.0, 30.0);
			const float Thick = .055f * (1.f + .35f * FMath::Sin(Time * 11.f + Index * 2.f));
			Each.Tether->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ((B - A).GetSafeNormal()).ToQuat(), (A + B) * 0.5, FVector(Thick, Thick, (B - A).Size() / 100.0)));
		}
	}
}

FAshenBossView UAshenGuardianComponent::View() const
{
	FAshenBossView Out;
	if (!Def || !bAwake || bOver)
	{
		return Out;
	}
	Out.bOn = true;
	Out.Name = FAshenGuardianDef::NameOn(FloorNumber) + TEXT(", ") + Def->Title;
	Out.Colour = FLinearColor(FColor::FromHex(Def->Colour));
	Out.Health = AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(GetOwner(), TEXT("Max HP"), 1.0), 1.0);
	Out.Stagger = Reeling / 100.f;
	Out.Phase = Step + 1;
	Out.Phases = Phases();
	Out.bDown = Down > 0.f;
	Out.bBerserk = bBerserk;
	if (const FGuardMove* Words = GuardMove(Casting))
	{
		Out.Cast = Words->Name;
		Out.Tip = Words->Tip;
		Out.bAnswer = Words->bAnswer;
		Out.CastShare = FMath::Clamp(CastFor / FMath::Max(CastTime, .01f), 0.f, 1.f);
		Out.Broken = Casting == TEXT("doom") ? Broken : -1.f;
		if (Casting == TEXT("anchors"))
		{
			Out.Cast = FString::Printf(TEXT("%s: %d left"), Words->Name, LivingAnchors());
		}
	}
	return Out;
}

bool UAshenGuardianComponent::TryMove(FName Move)
{
#if WITH_EDITOR
	if (!Def || bOver || !GuardMove(Move))
	{
		return false;
	}
	bAwake = true;
	Clear();
	Down = Turning = 0.f;
	Casting = Move;
	CastFor = 0.f;
	CastTime = StartMove(Move);
	return true;
#else
	return false;
#endif
}

FString UAshenGuardianComponent::Describe() const
{
	return FString::Printf(TEXT("%s hp %.0f/%.0f phase %d/%d move %s %.1f/%.1f zones %d safe %d anchors %d reeling %.0f down %.1f broken %.2f awake %d for %.0f at %.0f,%.0f hero %.0f,%.0f"), Def ? *FAshenGuardianDef::NameOn(FloorNumber) : TEXT("none"),
		AshenCombat::GetNumber(GetOwner(), TEXT("Current HP")), AshenCombat::GetNumber(GetOwner(), TEXT("Max HP")), Step + 1, Phases(), *Casting.ToString(), CastFor, CastTime, Zones.Num(), Safe.Num(), LivingAnchors(), Reeling, Down, Broken,
		bAwake ? 1 : 0, FightFor, BossAt().X, BossAt().Y, HeroAt().X, HeroAt().Y);
}

FVector UAshenGuardianComponent::SafePlace() const
{
	return World(Safe.IsEmpty() ? HeroAt() : Safe[0].At, 100.f);
}
