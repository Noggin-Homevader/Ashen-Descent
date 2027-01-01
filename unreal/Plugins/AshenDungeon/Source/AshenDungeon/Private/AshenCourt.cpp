#include "AshenCourt.h"
#include "Components/TextRenderComponent.h"

#include "AshenModels.h"
#include "AshenSave.h"
#include "AshenSparks.h"
#include "AshenWild.h"
#include "Components/PointLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

// ---- water

static TWeakObjectPtr<UWorld> BodiesOf;
static TArray<FBox> Bodies;

void AshenWaters::Know(UWorld* World, const FBox& Body)
{
	if (BodiesOf != World)
	{
		BodiesOf = World;
		Bodies.Reset();
	}
	Bodies.Add(Body);
}

bool AshenWaters::At(UWorld* World, const FVector& Where, double& Level)
{
	static TWeakObjectPtr<UWorld> Known;
	static TArray<TWeakObjectPtr<UPrimitiveComponent>> Sheets;
	static double Looked = -100.0;
	if (!World)
	{
		return false;
	}
	if (BodiesOf == World)
	{
		for (const FBox& Body : Bodies)
		{
			FHitResult Over;
			if (Where.X > Body.Min.X && Where.X < Body.Max.X && Where.Y > Body.Min.Y && Where.Y < Body.Max.Y && Where.Z > Body.Min.Z && Where.Z - Body.Max.Z < 620.0
				&& !World->LineTraceSingleByObjectType(Over, FVector(Where.X, Where.Y, Body.Max.Z + 260.0), FVector(Where.X, Where.Y, Body.Max.Z + 6.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				Level = Body.Max.Z;
				return true;
			}
		}
	}
	const double Now = World->GetTimeSeconds();
	if (Known != World || Now - Looked > 6.0 || Now < Looked)
	{
		Known = World;
		Looked = Now;
		Sheets.Reset();
		for (TActorIterator<AActor> Each(World); Each; ++Each)
		{
			TInlineComponentArray<UPrimitiveComponent*> Pieces(*Each);
			for (UPrimitiveComponent* Piece : Pieces)
			{
				for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
				{
					const UMaterialInterface* Paint = Piece->GetMaterial(Slot);
					const UMaterial* Base = Paint ? Paint->GetMaterial() : nullptr;
					if (Base && Base->GetName().Contains(TEXT("Water")) && !Base->GetName().Contains(TEXT("Ball")) && !Base->GetName().Contains(TEXT("Fall")) && Piece->Bounds.BoxExtent.X > 60.0 && Piece->Bounds.BoxExtent.Y > 60.0)
					{
						Sheets.Add(Piece);
						break;
					}
				}
			}
		}
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Sheet : Sheets)
	{
		const UPrimitiveComponent* Piece = Sheet.Get();
		if (!Piece || !Piece->IsVisible() || Piece->GetOwner()->IsHidden())
		{
			continue;
		}
		const FBox Box = Piece->Bounds.GetBox();
		if (Where.X < Box.Min.X || Where.X > Box.Max.X || Where.Y < Box.Min.Y || Where.Y > Box.Max.Y || Where.Z < Box.Min.Z - 60.0 || Where.Z - Box.Max.Z > 620.0)
		{
			continue;
		}
		// No land stands over it here.
		const double Top = Box.Max.Z;
		FHitResult Land;
		if (!World->LineTraceSingleByObjectType(Land, FVector(Where.X, Where.Y, Top + 170.0), FVector(Where.X, Where.Y, Top + 3.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			Level = Top;
			return true;
		}
	}
	return false;
}

bool AshenWaters::Before(UWorld* World, const FVector& From, const FVector& Way, FVector& Out)
{
	const FVector Flat = Way.GetSafeNormal2D();
	for (const double Far : { 330.0, 430.0, 250.0, 540.0, 180.0 })
	{
		for (const double Aside : { 0.0, 14.0, -14.0 })
		{
			const FVector Spot = From + Flat.RotateAngleAxis(Aside, FVector::UpVector) * Far;
			double Level = 0.0;
			if (At(World, Spot, Level) && From.Z - Level < 560.0 && From.Z > Level)
			{
				Out = FVector(Spot.X, Spot.Y, Level);
				return true;
			}
		}
	}
	return false;
}

// ---- where the water stirs

AAshenFishSpot::AAshenFishSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Fish = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fish"));
	Fish->SetupAttachment(RootComponent);
	Fish->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fish->SetCanEverAffectNavigation(false);
	Fish->SetVisibility(false);
}

AAshenFishSpot* AAshenFishSpot::Stir(UWorld* World, const FVector& Water)
{
	AAshenFishSpot* Made = World->SpawnActor<AAshenFishSpot>(Water, FRotator::ZeroRotator);
	if (Made)
	{
		Made->Fish->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/AshenDescent/Craft/fish_leap/StaticMeshes/fish_leap.fish_leap"), nullptr, LOAD_NoWarn | LOAD_Quiet));
		Made->UntilLeap = FMath::FRandRange(1.f, 5.f);
	}
	return Made;
}

int32 AAshenFishSpot::Scatter(UWorld* World, const FVector& About, float Reach, int32 Count)
{
	int32 Made = 0;
	TArray<FVector> Taken;
	for (int32 Try = 0; Try < 700 && Made < Count; ++Try)
	{
		const FVector Spot = About + FRotator(0.f, FMath::FRand() * 360.f, 0.f).Vector() * Reach * FMath::Sqrt(FMath::FRand());
		double Level = 0.0;
		if (!AshenWaters::At(World, Spot, Level) || Taken.ContainsByPredicate([&Spot](const FVector& Other) { return FVector::Dist2D(Spot, Other) < 900.0; }))
		{
			continue;
		}
		// Somewhere to stand within a cast of it.
		bool bBank = false;
		for (int32 Side = 0; Side < 8 && !bBank; ++Side)
		{
			const FVector Bank = Spot + FRotator(0.f, Side * 45.f, 0.f).Vector() * 340.0;
			FHitResult Land;
			double Other = 0.0;
			bBank = !AshenWaters::At(World, Bank, Other) && World->LineTraceSingleByObjectType(Land, FVector(Bank.X, Bank.Y, Level + 420.0), FVector(Bank.X, Bank.Y, Level - 30.0), FCollisionObjectQueryParams(ECC_WorldStatic)) && Land.ImpactNormal.Z > 0.8;
		}
		if (bBank)
		{
			Taken.Add(Spot);
			Made += Stir(World, FVector(Spot.X, Spot.Y, Level)) ? 1 : 0;
		}
	}
	return Made;
}

AAshenFishSpot* AAshenFishSpot::Near(UWorld* World, const FVector& From, float Reach)
{
	AAshenFishSpot* Found = nullptr;
	double Nearest = Reach;
	for (TActorIterator<AAshenFishSpot> Each(World); Each; ++Each)
	{
		const double Far = FVector::Dist2D(Each->GetActorLocation(), From);
		if (Far < Nearest && !Each->IsHidden() && FMath::Abs(From.Z - Each->GetActorLocation().Z) < 640.0)
		{
			Nearest = Far;
			Found = *Each;
		}
	}
	return Found;
}

void AAshenFishSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsHidden())
	{
		return;
	}
	const FAshenLook Water = FAshenLook::Of(TEXT("Water"));
	UntilRing -= DeltaSeconds;
	if (UntilRing <= 0.f)
	{
		UntilRing = FMath::FRandRange(0.9f, 1.5f);
		AAshenSparks::Play(GetWorld(), GetActorLocation() + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 62.f), EAshenSpell::Pulse, FMath::FRandRange(85.f, 130.f), 0.f, nullptr, &Water);
	}
	UntilLeap -= DeltaSeconds;
	if (UntilLeap <= 0.f && Leap < 0.f)
	{
		UntilLeap = FMath::FRandRange(3.5f, 8.f);
		Leap = 0.f;
		Way = FMath::FRand() * 360.f;
		AAshenSparks::Play(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 10.f), EAshenSpell::ShotBurst, 50.f, 0.f, nullptr, &Water);
	}
	if (Leap >= 0.f)
	{
		// Up out of it in an arc, and nose first back in.
		Leap += DeltaSeconds / 0.75f;
		const float U = FMath::Min(Leap, 1.f);
		const FRotator Turn(0.f, Way, 0.f);
		Fish->SetVisibility(U < 1.f);
		Fish->SetRelativeLocationAndRotation(Turn.Vector() * (U - 0.5f) * 130.f + FVector(0.f, 0.f, FMath::Sin(U * UE_PI) * 85.f - 14.f), (Turn.Quaternion() * FRotator(62.f - 124.f * U, 180.f, 0.f).Quaternion()).Rotator());
		if (Leap >= 1.f)
		{
			Leap = -1.f;
			AAshenSparks::Play(GetWorld(), GetActorLocation() + Turn.Vector() * 60.f + FVector(0.f, 0.f, 10.f), EAshenSpell::ShotBurst, 46.f, 0.f, nullptr, &Water);
		}
	}
}

// ---- the court

AAshenCourt::AAshenCourt()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* AAshenCourt::Put(const FString& Model, double Ahead, double Right, float Yaw, float Size, bool bSolid, FVector* Where)
{
	FVector At = Frame.TransformPosition(FVector(Ahead, Right, 0.0));
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.0, 0.0, 420.0), At - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		At = Ground.ImpactPoint + FVector(0.0, 0.0, Raised);
	}
	if (Where)
	{
		*Where = At;
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), *Model, *Model, *Model), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(this);
	Made->SetStaticMesh(Mesh);
	Made->SetupAttachment(RootComponent);
	Made->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Made->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Made->RegisterComponent();
	Made->SetWorldLocationAndRotation(At, FRotator(0.f, Frame.Rotator().Yaw + Yaw, 0.f));
	Made->SetWorldScale3D(FVector(Size));
	return Made;
}

void AAshenCourt::Grow(int32 Kind, double Ahead, double Right, int32 Town)
{
	// What the town can grow: plain stuff in the first, better in the later ones.
	const int32 Rank = FMath::Clamp(1 + Town / 2, 1, Kind == 2 ? 3 : 4);
	TArray<const FAshenMaterial*> Fits;
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		if ((Kind == 2 ? Each.Sort().StartsWith(TEXT("herb")) : Each.Sort() == (Kind == 0 ? TEXT("metal") : TEXT("wood"))) && Each.Tier() == Rank)
		{
			Fits.Add(&Each);
		}
	}
	if (Fits.IsEmpty())
	{
		return;
	}
	const FAshenMaterial& What = *Fits[Places.Num() % Fits.Num()];
	FPlace& Made = Places.AddDefaulted_GetRef();
	Made.Kind = Kind;
	Made.Gives = What.Key;
	Made.Rank = Rank;
	Made.Reach = Kind == 2 ? 150.f : 190.f;
	const FString Name(What.Name);
	Made.Say = Kind == 0 ? Name.Replace(TEXT(" Ingot"), TEXT(" vein")).Replace(TEXT(" Shard"), TEXT(" outcrop")) : Name.Replace(TEXT(" Plank"), TEXT(" timber")).Replace(TEXT(" Stave"), TEXT(" timber"));
	FVector At = Frame.TransformPosition(FVector(Ahead, Right, 0.0));
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, At + FVector(0.0, 0.0, 300.0), At - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		At = Ground.ImpactPoint;
	}
	Made.At = At;
	const FTransform Stands(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), At);
	UStaticMeshComponent* Seen = nullptr;
	if (Kind == 1)
	{
		Seen = AshenWild::Timber(this, Rank, Stands, false);
	}
	if (!Seen)
	{
		const TCHAR* File = Kind == 0 ? TEXT("gv_vein0") : What.Sort() == TEXT("herbmp") ? TEXT("gt_moonpetal") : TEXT("gt_ashbloom");
		Seen = NewObject<UStaticMeshComponent>(this);
		Seen->SetStaticMesh(AshenModels::Pack(TEXT("Items"), File));
		Seen->SetupAttachment(RootComponent);
		Seen->SetCollisionProfileName(TEXT("NoCollision"));
		Seen->RegisterComponent();
		Seen->SetWorldTransform(Stands);
		Seen->SetWorldScale3D(FVector(Kind == 0 ? 1.25f : 1.1f));
		if (Kind == 0)
		{
			for (int32 Slot = 2; Slot < Seen->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInterface* Base = Seen->GetMaterial(Slot))
				{
					UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Base, Seen);
					Own->SetVectorParameterValue(TEXT("BaseColorFactor"), FLinearColor(FColor::FromHex(What.Colour)) * 0.8f);
					Seen->SetMaterial(Slot, Own);
				}
			}
		}
	}
	Made.Seen = Seen;
}

void AAshenCourt::Lay(int32 Town, const FTransform& Middle, const FTransform& Market)
{
	// The stalls first, on their square by the fountain; then the yards.
	MarketFrame = Market;
	Frame = Market;
	auto Open = [this](const FString& Model, double Ahead, double Right, float Yaw, const TCHAR* Page, const TCHAR* Tab, const TCHAR* Say, float Reach, double Front)
	{
		FVector At;
		Put(Model, Ahead, Right, Yaw, 1.f, true, &At);
		if (Page)
		{
			FPlace& Made = Places.AddDefaulted_GetRef();
			// The models look along their own +Y.
			Made.At = At + FRotator(0.f, Frame.Rotator().Yaw + Yaw, 0.f).RotateVector(FVector(0.0, Front, 0.0));
			Made.Reach = Reach;
			Made.Page = Page;
			Made.Tab = Tab;
			Made.Say = Say;
		}
		return At;
	};
	auto Lamp = [this](const FVector& At, float Strength, const FLinearColor& Colour)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Strength;
		Light->AttenuationRadius = 780.f;
		Light->LightColor = Colour.ToFColor(true);
		Light->SourceRadius = 10.f;
		Light->CastShadows = false;
		Light->RegisterComponent();
		Light->SetWorldLocation(At);
		Lamps.Add(Light);
	};
	const FLinearColor Warm(1.f, 0.62f, 0.3f);
	// Along the wall, looking back toward the town (-Ahead): the market, the kitchen, then a yard to each trade.
	constexpr float Back = 90.f;
	struct FStall { const TCHAR* Model; const TCHAR* Page; const TCHAR* Say; };
	static const FStall Stalls[] = { { TEXT("stall_bread"), TEXT("stall_bread"), TEXT("Trade with the baker") }, { TEXT("stall_cheese"), TEXT("stall_cheese"), TEXT("Trade with the cheesemonger") }, { TEXT("stall_fruit"), TEXT("stall_fruit"), TEXT("Trade with the fruit seller") }, { TEXT("stall_spice"), TEXT("stall_spice"), TEXT("Trade with the spice trader") } };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector At = Open(Stalls[Index].Model, 520.0, -2350.0 + Index * 400.0, Back, Stalls[Index].Page, TEXT(""), Stalls[Index].Say, 200.f, 150.0);
		Lamp(At + FVector(-90.0, 90.0, 205.0), 14.f, Warm);
	}
	// Four more across the way, looking at the first, so that it is a street with an arch to walk in by.
	struct FAcross { const TCHAR* Model; const TCHAR* Page; const TCHAR* Tab; const TCHAR* Say; };
	static const FAcross Others[] = { { TEXT("stall_lamps"), TEXT("tra"), TEXT("Sell"), TEXT("Sell to the lamp seller") }, { TEXT("stall_cloth"), TEXT("tra"), TEXT("Pouches and scrolls"), TEXT("Trade with the cloth merchant") },
		{ TEXT("stall_pots"), TEXT("sup"), TEXT("Potions and tonics"), TEXT("Trade with the potter: flasks, filled") }, { TEXT("stall_flowers"), TEXT("craft"), TEXT("Herb bench"), TEXT("Press herbs with the flower seller") } };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector At = Open(Others[Index].Model, -200.0, -2350.0 + Index * 400.0, Back + 180.f, Others[Index].Page, Others[Index].Tab, Others[Index].Say, 200.f, 150.0);
		Lamp(At + FVector(90.0, -90.0, 205.0), 14.f, Warm);
	}
	{
		const FVector Way = Open(TEXT("market_arch"), 160.0, -2640.0, 0.f, nullptr, nullptr, nullptr, 0.f, 0.0);
		UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this);
		Name->SetupAttachment(RootComponent);
		Name->RegisterComponent();
		Name->SetWorldLocationAndRotation(Way + FVector(0.0, -9.0, 372.0), FRotator(0.f, -90.f, 0.f));
		Name->SetText(FText::FromString(TEXT("LANTERN MARKET")));
		Name->SetHorizontalAlignment(EHTA_Center);
		Name->SetVerticalAlignment(EVRTA_TextCenter);
		Name->SetWorldSize(36.f);
		Name->SetTextRenderColor(FColor(255, 226, 160));
	}
	Frame = Middle;
	// The artisans' hall: one roof over the saw, the herbs, the kitchen and the furnace, open to the street and to the yard behind.
	constexpr double HallAhead = 560.0, HallRight = 300.0;
	Raised = 11.5;
	Open(TEXT("court_saw"), HallAhead, HallRight - 640.0, Back, TEXT("craft"), TEXT("Sawmill"), TEXT("Work the sawmill"), 220.f, 150.0);
	Open(TEXT("hall_herbs"), HallAhead + 60.0, HallRight - 250.0, Back, TEXT("craft"), TEXT("Herb bench"), TEXT("Work at the herb bench"), 190.f, 120.0);
	Lamp(Open(TEXT("hall_kitchen"), HallAhead, HallRight + 170.0, Back, TEXT("craft"), TEXT("Cooking"), TEXT("Cook at the hall's fire"), 220.f, 90.0) + FVector(60.0, 0.0, 150.0), 46.f, FLinearColor(1.f, 0.5f, 0.18f));
	Lamp(Open(TEXT("court_smelter"), HallAhead, HallRight + 630.0, Back, TEXT("craft"), TEXT("Smelting"), TEXT("Smelt ore in the furnace"), 210.f, 160.0) + FVector(-120.0, 0.0, 90.0), 40.f, FLinearColor(1.f, 0.45f, 0.14f));
	Raised = 0.0;
	{
		FVector Foot;
		Put(TEXT("hall_frame"), HallAhead, HallRight, Back, 1.f, true, &Foot);
		if (UStaticMeshComponent* Roof = Put(TEXT("hall_roof"), HallAhead, HallRight, Back, 1.f, true))
		{
			Roof->SetWorldLocation(Foot);
			// The eye stays under the roof with whoever is beneath it.
			Roof->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		}
		struct FSign { double Along, Out, Up; const TCHAR* Text; float Size; };
		// Along is the hall's length from its middle, Out toward the street.
		static const FSign Signs[] = { { -640.0, 355.6, 348.0, TEXT("SAWMILL"), 27.f }, { -250.0, 355.6, 348.0, TEXT("HERBALIST"), 27.f }, { 170.0, 355.6, 348.0, TEXT("KITCHEN"), 27.f }, { 660.0, 355.6, 348.0, TEXT("SMELTER"), 27.f }, { 0.0, 398.0, 470.0, TEXT("ARTISANS' HALL"), 42.f } };
		for (const FSign& Each : Signs)
		{
			UTextRenderComponent* Name = NewObject<UTextRenderComponent>(this);
			Name->SetupAttachment(RootComponent);
			Name->RegisterComponent();
			Name->SetWorldLocationAndRotation(FVector(Frame.TransformPosition(FVector(HallAhead - Each.Out, HallRight + Each.Along, 0.0)).X, Frame.TransformPosition(FVector(HallAhead - Each.Out, HallRight + Each.Along, 0.0)).Y, Foot.Z + Each.Up), FRotator(0.f, Frame.Rotator().Yaw + 180.f, 0.f));
			Name->SetText(FText::FromString(Each.Text));
			Name->SetHorizontalAlignment(EHTA_Center);
			Name->SetVerticalAlignment(EVRTA_TextCenter);
			Name->SetWorldSize(Each.Size);
			Name->SetTextRenderColor(FColor(255, 226, 160));
		}
		for (const double Along : { -430.0, -90.0, 430.0 })
		{
			Lamp(FVector(Frame.TransformPosition(FVector(HallAhead - 60.0, HallRight + Along, 0.0)).X, Frame.TransformPosition(FVector(HallAhead - 60.0, HallRight + Along, 0.0)).Y, Foot.Z + 330.0), 20.f, Warm);
		}
	}
	Open(TEXT("court_quarry"), 600.0, 1660.0, Back, nullptr, nullptr, nullptr, 0.f, 0.0);
	const FVector Pool = Open(TEXT("court_pool"), -40.0, 2500.0, Back + 180.f, nullptr, nullptr, nullptr, 0.f, 0.0);
	const FVector Fish = Open(TEXT("stall_fish"), 560.0, 2400.0, Back, TEXT("craft"), TEXT("Fishmonger"), TEXT("Trade with the fishmonger"), 200.f, 150.0);
	Lamp(Fish + FVector(-90.0, 90.0, 205.0), 14.f, Warm);
	Open(TEXT("court_rack"), 420.0, 2800.0, Back + 90.f, nullptr, nullptr, nullptr, 0.f, 0.0);
	Open(TEXT("court_board"), -520.0, -900.0, Back, TEXT("craft"), TEXT("Professions"), TEXT("Read the artisans' board"), 210.f, 100.0);
	if (UMaterialInterface* Liquid = AshenWild::Water(this, AshenWild::EWater::Mire))
	{
		UStaticMeshComponent* Water = NewObject<UStaticMeshComponent>(this);
		Water->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Water->SetupAttachment(RootComponent);
		Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Water->SetCastShadow(false);
		Water->SetMaterial(0, Liquid);
		Water->RegisterComponent();
		Water->SetWorldLocation(Pool + FVector(0.0, 0.0, 34.0));
		Water->SetWorldScale3D(FVector(3.7f, 3.7f, 1.f));
	}
	AAshenFishSpot* Rich = AAshenFishSpot::Stir(GetWorld(), Pool + FVector(0.0, 0.0, 34.0));
	if (Rich)
	{
		Rich->SetOwner(this);
	}
	// The woodlot, the rock face and the beds, nearest the way in.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		// Timber at the saw's end of the hall, stone at the furnace's.
		Grow(1, 240.0 + (Index % 2) * 260.0, -1010.0 - Index * 190.0, Town);
		Grow(0, 340.0, 1440.0 + Index * 170.0, Town);
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		// The beds before the herb bench, with a way between them.
		Put(TEXT("court_bed"), -60.0, 50.0 + (Index ? 190.0 : -190.0), Back, 1.f, true);
		Grow(2, -60.0, 5.0 + (Index ? 190.0 : -190.0), Town);
		Grow(2, -60.0, 95.0 + (Index ? 190.0 : -190.0), Town);
	}
	for (const double Side : { -1.0, 1.0 })
	{
		Put(TEXT("court_fence"), -470.0, 300.0 + Side * 700.0, Back, 1.f, true);
	}
}

int32 AAshenCourt::PlaceAt(const FVector& Where) const
{
	int32 Found = INDEX_NONE;
	double Nearest = 1.0;
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const FPlace& Each = Places[Index];
		// Whichever is nearest for its size.
		const double Share = FVector::Dist2D(Each.At, Where) / FMath::Max(Each.Reach, 1.f);
		if (Each.Back <= 0.f && Share < Nearest && FMath::Abs(Each.At.Z - Where.Z) < 330.0)
		{
			Nearest = Share;
			Found = Index;
		}
	}
	return Found;
}

FString AAshenCourt::Reap(int32 Index)
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !Places.IsValidIndex(Index) || Places[Index].Kind < 0 || Places[Index].Back > 0.f)
	{
		return FString();
	}
	FPlace& Taken = Places[Index];
	Taken.Back = 75.f;
	if (Taken.Seen.IsValid())
	{
		Taken.Seen->SetVisibility(false, true);
	}
	const int32 Over = FMath::Max(0, Game->ToolRank(Taken.Kind) - Taken.Rank), Count = 1 + (FMath::FRand() < 0.3f * Over ? 1 : 0);
	Game->Gain(Taken.Gives, Count);
	return FString::Printf(TEXT("+%d %s"), Count, UAshenGame::MaterialOf(Taken.Gives)->Name);
}

void AAshenCourt::Hide(bool bAway)
{
	SetActorHiddenInGame(bAway);
	for (UPointLightComponent* Lamp : Lamps)
	{
		Lamp->SetVisibility(!bAway);
	}
	for (TActorIterator<AAshenFishSpot> Each(GetWorld()); Each; ++Each)
	{
		Each->SetActorHiddenInGame(bAway);
	}
}

void AAshenCourt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (FPlace& Each : Places)
	{
		if (Each.Back > 0.f)
		{
			Each.Back -= DeltaSeconds;
			if (Each.Back <= 0.f && Each.Seen.IsValid())
			{
				Each.Seen->SetVisibility(true, true);
			}
		}
	}
}

bool AAshenCourt::Counter(int32 Which, FVector& At, float& Yaw) const
{
	if (Which < 0 || Which > 8)
	{
		return false;
	}
	const bool bAcross = Which >= 4 && Which < 8;
	const FVector Spot = Which == 8 ? FVector(588.0, 2420.0, 0.0) : FVector(bAcross ? -228.0 : 548.0, -2350.0 + (Which % 4) * 400.0 + 22.0, 0.0);
	const FTransform& Mine = Which == 8 ? Frame : MarketFrame;
	At = Mine.TransformPosition(Spot);
	Yaw = Mine.Rotator().Yaw + (bAcross ? 0.f : 180.f);
	return true;
}
