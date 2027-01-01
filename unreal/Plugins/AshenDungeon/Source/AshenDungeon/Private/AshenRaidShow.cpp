#include "AshenRaid.h"

#include "AshenCombat.h"
#include "AshenFlow.h"
#include "AshenRaidBody.h"
#include "AshenSparks.h"
#include "AshenVoice.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"

// What each attack of a raid boss looks like. The marked ground says where it will land; this is what lands there: the hill's
// slabs breaking upward, boulders that really roll, a tide that really comes in, a lashing tongue, spires of ice, a door in the dark.

using namespace AshenFlow;

namespace
{
	constexpr float Px = 3.4f;

	/** How an element looks in a boss's hands. */
	struct FElementShow
	{
		const TCHAR* Sheet;       // the simulated stuff of it
		const TCHAR* Second;
		float Mote, Cord, Smoke;  // the shapes of its sparks, its cords and how far it is smoke
		float Fall;
		const TCHAR* Spike;       // what breaks out of the ground
	};

	const FElementShow& ShowOf(FName Element)
	{
		static const TMap<FName, FElementShow> All = {
			{ TEXT("Earth"), { TEXT("smoke"), TEXT("blast"), 7.f, 4.f, .92f, 900.f, TEXT("fx_rock") } },
			{ TEXT("Fire"), { TEXT("flame"), TEXT("blast"), 0.f, 3.f, .1f, -90.f, TEXT("fx_lava") } },
			{ TEXT("Death"), { TEXT("wisp"), TEXT("smoke"), 0.f, 3.f, .5f, -60.f, TEXT("fx_hand") } },
			{ TEXT("Lightning"), { TEXT("bolt"), TEXT("blast"), 1.f, 0.f, 0.f, 200.f, TEXT("fx_glass") } },
			{ TEXT("Shadow"), { TEXT("smoke"), TEXT("wisp"), 2.f, 3.f, .9f, -40.f, TEXT("fx_glass") } },
			{ TEXT("Water"), { TEXT("splash"), TEXT("wisp"), 5.f, 1.f, .45f, 760.f, TEXT("fx_tentacle") } },
			{ TEXT("Nature"), { TEXT("leaf"), TEXT("smoke"), 3.f, 4.f, .55f, 90.f, TEXT("fx_thorn") } },
			{ TEXT("Arcane"), { TEXT("wisp"), TEXT("splash"), 6.f, 1.f, .15f, 60.f, TEXT("fx_tentacle") } },
			{ TEXT("Ice"), { TEXT("frost"), TEXT("gust"), 2.f, 3.f, .35f, 420.f, TEXT("fx_ice") } } };
		const FElementShow* Found = All.Find(Element);
		return Found ? *Found : All[TEXT("Earth")];
	}

	FLayer Of_(EStuff Stuff, const TCHAR* Sheet, const FAshenLook& Look, float Mode)
	{
		FLayer Made;
		Made.Stuff = Stuff;
		Made.Sheet = Sheet;
		Made.Hot = Look.Main;
		Made.Cool = Look.Second * .45f;
		Made.Mode = Mode;
		Made.Glow = 2.2f;
		Made.Curl = 80.f;
		return Made;
	}

	float Pop(float U)
	{
		// Up, a little past, and settled.
		U = FMath::Clamp(U, 0.f, 1.f);
		return 1.f - FMath::Pow(1.f - U, 3.f) * (1.f - 1.9f * U);
	}
}

UStaticMeshComponent* AAshenRaid::Thing(const TCHAR* Name, float Scale)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Craft/%s/StaticMeshes/%s.%s"), Name, Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Made = NewObject<UStaticMeshComponent>(this);
	Made->SetStaticMesh(Mesh);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetupAttachment(RootComponent);
	Made->RegisterComponent();
	Made->SetWorldScale3D(FVector(Scale));
	const FAshenLook Look = Hue();
	const FLinearColor Lit = FMath::Lerp(Look.Main, Look.Second, .25f);
	if (UMaterialInstanceDynamic* Paint = Made->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Rune"), Lit);
		Paint->SetVectorParameterValue(TEXT("Gem"), FMath::Lerp(Lit, FLinearColor(.55f, .85f, 1.f), Look.Element == TEXT("Ice") ? .5f : 0.f));
		Paint->SetVectorParameterValue(TEXT("Liquid"), Def->Key == FString(TEXT("vhool")) && Tier == 1 ? FLinearColor(.05f, .11f, .07f) : Lit * .35f);
		Paint->SetScalarParameterValue(TEXT("Loose"), 1.f);
		Paint->SetScalarParameterValue(TEXT("Live"), 2.f);
		Paint->SetScalarParameterValue(TEXT("Power"), 6.f);
		Paint->SetScalarParameterValue(TEXT("GemPower"), 1.5f);
	}
	Made->SetVisibility(false);
	return Made;
}

void AAshenRaid::Raise(const TCHAR* Name, EWay Way, const FVector2D& From, const FVector2D& To, float Wait, float Takes, float Holds, float Scale, float Yaw)
{
	// The oldest make room: the field never fills up.
	if (Things.Num() >= 70)
	{
		return;
	}
	UStaticMeshComponent* Mesh = Thing(Name, Scale);
	if (!Mesh)
	{
		return;
	}
	Mesh->SetWorldRotation(FRotator(0.f, Yaw, 0.f));
	Things.Add({ Mesh, Way, From, To, -Wait, Takes, Holds, Scale, Yaw, FMath::FRand() });
}

void AAshenRaid::Spend(const FLayer& Layer, const FVector& Where)
{
	AshenFlow::Spawn(GetWorld(), nullptr, Where, Layer);
}

/** Everything that flies up when something lands. */
void AAshenRaid::Burst(const FVector2D& Place, float Radius, float Force)
{
	const FAshenLook Look = Hue();
	const FElementShow& Show = ShowOf(Look.Element);
	const float R = Radius * Px;
	const FVector Where = World(Place, 12.f);
	const bool bSoil = Show.Smoke > .5f;
	FLayer Middle_ = Of_(EStuff::Fluid, Show.Sheet, Look, Show.Smoke);
	Middle_.Form = Disc; Middle_.Reach = R * .45f; Middle_.Count = FMath::RoundToInt(9 * Force); Middle_.Size = R * .5f; Middle_.SizeEnd = R * 1.25f; Middle_.Up = 260.f * Force; Middle_.Out = R * .5f; Middle_.Fall = Show.Fall * .25f; Middle_.Life = .85f; Middle_.Turn = 40.f; Middle_.Glow = bSoil ? 1.f : 2.6f; Middle_.Offset = FVector(0.f, 0.f, 40.f);
	if (Look.Element == TEXT("Earth")) { Middle_.Hot = FLinearColor(.42f, .34f, .25f); Middle_.Cool = FLinearColor(.13f, .10f, .07f); }
	Spend(Middle_, Where);
	FLayer Bits = Of_(EStuff::Motes, TEXT(""), Look, Show.Mote);
	Bits.Form = Ring; Bits.Reach = R * .35f; Bits.Count = FMath::RoundToInt(70 * Force); Bits.Size = Show.Mote == 7.f ? 17.f : Show.Mote == 2.f ? 13.f : 7.f; Bits.SizeEnd = Bits.Size * .4f; Bits.Up = 620.f * Force; Bits.Out = R * 1.1f; Bits.Fall = FMath::Max(Show.Fall, 380.f); Bits.Life = 1.05f; Bits.Glow = bSoil && Show.Mote == 7.f ? 1.f : 5.f; Bits.Stretch = Show.Mote == 1.f ? 1.4f : .3f;
	Spend(Bits, Where);
	FLayer Wave = Of_(EStuff::Flat, TEXT("shock"), Look, 0.f);
	Wave.Form = Disc; Wave.Reach = 1.f; Wave.Count = 1; Wave.Size = R * .5f; Wave.SizeEnd = R * 2.6f; Wave.Life = .5f; Wave.Spread = 0.f; Wave.Curl = 0.f; Wave.Glow = 2.f;
	Spend(Wave, Where);
	if (Look.Element == TEXT("Lightning"))
	{
		// The bolt itself.
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FLayer Bolt = Of_(EStuff::Cord, TEXT(""), Look, 0.f);
			Bolt.Form = Line; Bolt.Count = 44; Bolt.Size = Index ? 12.f : 40.f; Bolt.SizeEnd = .4f; Bolt.Life = Index ? .24f : .38f; Bolt.Spread = 0.f; Bolt.Curl = Index ? 160.f : 90.f; Bolt.Grain = 9.f; Bolt.Flicker = 22.f; Bolt.Glow = 6.f; Bolt.Wander = FMath::FRand() * 40.f; Bolt.Out = .25f; Bolt.Turn = 1.f; Bolt.FadeIn = .03f; Bolt.Along = .7f;
			Bolt.Offset = FVector(FMath::FRandRange(-260.f, 260.f), FMath::FRandRange(-260.f, 260.f), 2200.f);
			Bolt.To = -Bolt.Offset;
			Spend(Bolt, Where);
		}
	}
}

/** The three furrows of a claw, and the claw's own arc through the air. */
void AAshenRaid::Rend(const FVector2D& From, double Way, float Wait)
{
	const FVector2D Dir(FMath::Cos(Way), FMath::Sin(Way));
	const float Yaw = FMath::RadiansToDegrees(Way);
	for (const float Turn : { -34.f, 0.f, 34.f })
	{
		const FVector2D Out = Dir.GetRotated(Turn);
		Raise(TEXT("fx_rend"), EWay::Tear, From + Out * 120.0, From + Out * 120.0, Wait + (Turn + 34.f) / 68.f * .12f, .16f, 1.5f, 1.35f, Yaw + Turn);
	}
	Later(FMath::Max(0.f, Wait - .10f), [this, From, Yaw, Dir]
	{
		if (!Able())
		{
			return;
		}
		FAshenLook Look = Hue();
		Look.Way = FRotator(0.f, Yaw, 0.f);
		Look.Blow = 1;
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			// Three claws side by side make one sweep.
			Look.Beat = Blows;
			AAshenSparks::Play(GetWorld(), World(From, 130.f + Edge * 95.f), EAshenSpell::Slash, (250.f + Edge * 38.f) * Px, 0.f, nullptr, &Look);
		}
		AshenVoice::PlayAt(this, TEXT("swing_heavy"), World(From), 1.4f);
		Later(.12f, [this, From, Dir] { Quake(World(From + Dir * 200.0), 1.2f); for (const float Far : { 200.f, 290.f }) { Burst(From + Dir * Far, 60.f, .8f); } });
	});
}

/** A thick beam with a hot heart, and what it does where it meets the ground. */
void AAshenRaid::Beam(const FVector& From, const FVector& To, float Wide, float Lasts)
{
	const FAshenLook Look = Hue();
	const FElementShow& Show = ShowOf(Look.Element);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FLayer Ray = Of_(EStuff::Cord, TEXT(""), Look, Index == 2 ? Show.Cord : 3.f);
		Ray.Form = Line; Ray.Count = 44; Ray.Size = Wide * (Index == 0 ? 2.4f : Index == 1 ? .8f : .3f); Ray.SizeEnd = .8f; Ray.Life = Lasts; Ray.Spread = 0.f; Ray.Curl = Index == 2 ? 46.f : 5.f; Ray.Grain = 5.f; Ray.Flicker = Index == 2 ? 20.f : 0.f; Ray.Glow = Index == 0 ? 1.1f : 5.f; Ray.Wander = FMath::FRand() * 30.f; Ray.Out = .25f; Ray.Turn = 1.f; Ray.FadeIn = .1f; Ray.Along = .7f;
		Ray.Hot = Index == 1 ? FMath::Lerp(Look.Main, FLinearColor::White, .6f) : Look.Main;
		Ray.To = To - From;
		Spend(Ray, From);
	}
}

void AAshenRaid::Lash(const FVector& From, const FVector& To)
{
	// Her tongue: wet, thick, and gone again.
	FAshenLook Flesh = Hue();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FLayer Whip = Of_(EStuff::Cord, TEXT(""), Flesh, Index ? 1.f : 4.f);
		Whip.Form = Line; Whip.Count = 44; Whip.Size = Index ? 34.f : 78.f; Whip.SizeEnd = .7f; Whip.Life = .42f; Whip.Spread = 0.f; Whip.Curl = 60.f; Whip.Grain = 2.4f; Whip.Glow = Index ? 1.6f : 1.f; Whip.Out = .25f; Whip.Turn = 1.f; Whip.FadeIn = .06f; Whip.Along = .7f; Whip.Wander = FMath::FRand() * 30.f;
		Whip.Hot = Index ? FLinearColor(1.f, .62f, .66f) : FLinearColor(.75f, .16f, .22f); Whip.Cool = FLinearColor(.28f, .03f, .06f);
		Whip.To = To - From;
		Spend(Whip, From);
	}
}

void AAshenRaid::Dress()
{
	if (Fresh.IsEmpty())
	{
		return;
	}
	const TArray<FZone> New = MoveTemp(Fresh);
	Fresh.Reset();
	const FAshenLook Look = Hue();
	const FName Element = Look.Element, Move = New[0].Move;
	const FElementShow& Show = ShowOf(Element);
	const FName Key(Def->Key);
	const float Wait = New[0].Left;
	const double Toward = FMath::DegreesToRadians(Facing);
	auto Turned = [] { return FMath::FRandRange(0.f, 360.f); };
	// Only so many of a crowd are given a body, evenly spread.
	auto Spaced = [&New](double Apart, int32 Most)
	{
		TArray<const FZone*> Out;
		for (const FZone& Each : New)
		{
			if (Out.Num() < Most && !Out.ContainsByPredicate([&](const FZone* Had) { return FVector2D::Distance(Had->At, Each.At) < Apart; }))
			{
				Out.Add(&Each);
			}
		}
		return Out;
	};
	auto Spike = [&](const FZone& Each, float Size, float Holds) { Raise(Show.Spike, EWay::Erupt, Each.At, Each.At, Each.Left, .16f, Holds, Size, Turned()); };

	if (Move == TEXT("cleave"))
	{
		Rend(At, Toward, Wait);
	}
	else if (Move == TEXT("mirror"))
	{
		TArray<FVector2D> From = ShadeAt;
		From.Add(At);
		for (const FVector2D& Each : From)
		{
			const FVector2D Way = HeroAt() - Each;
			Rend(Each, FMath::Atan2(Way.Y, Way.X), Wait);
		}
	}
	else if (Move == TEXT("slams") || Move.IsNone())
	{
		for (const FZone& Each : New)
		{
			Spike(Each, Each.Radius * Px / 135.f, .9f);
			// Ashkaroth strikes with its tail: a lance of the element from the sting.
			if (Key == TEXT("ash"))
			{
				Later(FMath::Max(0.f, Each.Left - .12f), [this, Place = Each.At] { if (Able()) Beam(Body->Tip(TEXT("sting")), World(Place, 10.f), 60.f, .3f); });
			}
		}
	}
	else if (Move == TEXT("rings") || Move == TEXT("buffet"))
	{
		for (const FZone* Each : Spaced(Move == TEXT("rings") ? 118.0 : 96.0, 34))
		{
			if (Each->Radius > 150.f)
			{
				Raise(Show.Spike, EWay::Erupt, Each->At, Each->At, Each->Left, .2f, .9f, 3.6f, Turned());
				continue;
			}
			Spike(*Each, Move == TEXT("rings") ? 1.15f : 1.5f, .8f);
		}
		if (Move == TEXT("buffet"))
		{
			// The gale off her wings, seen by what it carries.
			for (int32 Beat = 0; Beat < 3; ++Beat)
			{
				Later(Beat * .45f, [this]
				{
					FAshenLook Air = Hue();
					Air.Main = FMath::Lerp(Air.Main, FLinearColor::White, .6f);
					FLayer Gust = Of_(EStuff::Fluid, TEXT("gust"), Air, .4f);
					Gust.Form = Ring; Gust.Reach = 200.f * Px; Gust.Count = 26; Gust.Size = 260.f; Gust.SizeEnd = 620.f; Gust.Out = 1500.f; Gust.Drag = .4f; Gust.Life = 1.1f; Gust.Swirl = 200.f; Gust.Glow = .9f;
					Spend(Gust, World(At, 160.f));
					FLayer Snow = Of_(EStuff::Motes, TEXT(""), Air, 4.f);
					Snow.Form = Ring; Snow.Reach = 200.f * Px; Snow.Count = 220; Snow.Size = 9.f; Snow.SizeEnd = 6.f; Snow.Out = 1900.f; Snow.Drag = .3f; Snow.Life = 1.2f; Snow.Up = 60.f; Snow.Height = 300.f; Snow.Glow = 3.f; Snow.Stretch = .8f;
					Spend(Snow, World(At, 60.f));
				});
			}
		}
	}
	else if (Move == TEXT("lanes") || Move == TEXT("flight"))
	{
		// Each line is one thing that runs the length of it.
		int32 From = 0;
		TArray<TPair<FVector2D, FVector2D>> Lines;
		for (int32 Index = 1; Index <= New.Num(); ++Index)
		{
			if (Index == New.Num() || FVector2D::Distance(New[Index].At, New[Index - 1].At) > 60.0)
			{
				if (Index - From > 3) { Lines.Emplace(New[From].At, New[Index - 1].At); }
				From = Index;
			}
		}
		if (Move == TEXT("lanes"))
		{
			for (const TPair<FVector2D, FVector2D>& Each : Lines)
			{
				const FVector2D Along = Each.Value - Each.Key;
				const int32 Many = FMath::Clamp(FMath::RoundToInt(Along.Size() / 150.0), 1, 8);
				for (int32 Index = 0; Index < Many; ++Index)
				{
					const float U = (Index + .5f) / Many;
					const FVector2D Place = Each.Key + Along * U;
					Raise(Show.Spike, EWay::Erupt, Place, Place, Wait + U * .22f, .14f, .7f, Element == TEXT("Water") || Element == TEXT("Arcane") ? 1.9f : 1.25f, Turned());
				}
				Later(Wait, [this, Each] { if (Able()) { Beam(World(Each.Key, 40.f), World(Each.Value, 40.f), 46.f, .45f); Quake(World((Each.Key + Each.Value) / 2.0), .7f); } });
			}
		}
		else if (Lines.Num())
		{
			for (const FZone* Each : Spaced(130.0, 12))
			{
				Spike(*Each, 1.5f, .8f);
			}
		}
	}
	else if (Move == TEXT("crawl"))
	{
		for (const FZone& Each : New)
		{
			Raise(Show.Spike, EWay::Erupt, Each.At, Each.At, Each.Left, .14f, 1.6f, 1.15f, Turned());
		}
	}
	else if (Move == TEXT("landslide") || Move == TEXT("blacktide"))
	{
		// A band: everything in it goes the same way, from the last band toward the next.
		const bool bTide = Move == TEXT("blacktide");
		FVector2D Sum = FVector2D::ZeroVector, Least = New[0].At, Greatest = New[0].At;
		for (const FZone& Each : New)
		{
			Sum += Each.At / New.Num();
			Least = FVector2D::Min(Least, Each.At);
			Greatest = FVector2D::Max(Greatest, Each.At);
		}
		const bool bAcross = Greatest.X - Least.X < Greatest.Y - Least.Y;
		const double Now = bAcross ? Sum.X : Sum.Y;
		const double Step = FMath::Abs(Now - LastBand) < 330.0 ? FMath::Sign(Now - LastBand) : -FMath::Sign(Now);
		LastBand = Now;
		const FVector2D Way = bAcross ? FVector2D(Step, 0.0) : FVector2D(0.0, Step);
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
		for (const FZone* Each : Spaced(bTide ? 108.0 : 70.0, 18))
		{
			if (bTide)
			{
				// The wave stands across the way it goes; its own front looks along +Y.
				Raise(TEXT("fx_wave"), EWay::Surge, Each->At - Way * 130.0, Each->At + Way * 70.0, Each->Left - .35f, .75f, .25f, 1.95f, Yaw - 90.f);
			}
			else
			{
				Raise(TEXT("fx_boulder"), EWay::Roll, Each->At - Way * 150.0, Each->At + Way * 120.0, Each->Left - .38f, .72f, .1f, FMath::FRandRange(1.05f, 1.6f), Yaw);
			}
		}
	}
	else if (Move == TEXT("glass"))
	{
		for (const FZone& Each : New)
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const FVector2D Place = Each.At + FVector2D(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f));
				Raise(TEXT("fx_glass"), EWay::Erupt, Place, Place, Each.Left + Index * .06f, .14f, .9f, FMath::FRandRange(1.2f, 2.f), Turned());
			}
			// The sand runs like water before it goes.
			FAshenLook Melt = Look;
			FLayer Pool = Of_(EStuff::Flat, TEXT("flame"), Melt, .1f);
			Pool.Form = Disc; Pool.Reach = 60.f; Pool.Count = 3; Pool.Size = 260.f; Pool.SizeEnd = 620.f; Pool.Life = Each.Left; Pool.Spread = .1f; Pool.FadeIn = .3f; Pool.Glow = 1.4f; Pool.Turn = 30.f;
			Spend(Pool, World(Each.At, 9.f));
		}
	}
	else if (Move == TEXT("sinking") || Move == TEXT("lure"))
	{
		if (New[0].Radius > 200.f)
		{
			// Everything loose is drawn in and round and down.
			FLayer Pit = Of_(EStuff::Flat, TEXT("gust"), Look, .5f);
			Pit.Form = Disc; Pit.Reach = 1.f; Pit.Size = 640.f * Px; Pit.SizeEnd = 160.f * Px; Pit.Rate = 2.2f; Pit.Flow = Wait - .4f; Pit.Count = 1; Pit.Life = 1.6f; Pit.Spread = 0.f; Pit.Turn = 190.f; Pit.FadeIn = .3f; Pit.Glow = 1.4f;
			Spend(Pit, World(At, 14.f));
			FLayer Drawn = Of_(EStuff::Fluid, Move == TEXT("lure") ? TEXT("wisp") : TEXT("smoke"), Look, Move == TEXT("lure") ? .2f : .85f);
			Drawn.Form = Ring; Drawn.Reach = 330.f * Px; Drawn.Rate = 26.f; Drawn.Flow = Wait - .3f; Drawn.Size = 190.f; Drawn.SizeEnd = 60.f; Drawn.Out = -520.f; Drawn.Pull = .9f; Drawn.Swirl = 520.f; Drawn.Life = 1.7f; Drawn.Glow = 1.2f; Drawn.Drag = .4f;
			Spend(Drawn, World(At, 40.f));
			FLayer Grains = Of_(EStuff::Motes, TEXT(""), Look, Show.Mote);
			Grains.Form = Ring; Grains.Reach = 340.f * Px; Grains.Rate = 170.f; Grains.Flow = Wait - .2f; Grains.Size = 8.f; Grains.SizeEnd = 4.f; Grains.Out = -700.f; Grains.Pull = 1.1f; Grains.Swirl = 700.f; Grains.Life = 1.6f; Grains.Drag = .3f; Grains.Glow = 4.f;
			Spend(Grains, World(At, 30.f));
			for (int32 Index = 0; Index < 9; ++Index)
			{
				const double Angle = Index * UE_DOUBLE_TWO_PI / 9;
				const FVector2D Place = At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 225.0;
				Raise(Key == TEXT("vhool") ? TEXT("fx_tentacle") : Show.Spike, EWay::Erupt, Place, Place, Wait, .2f, 1.1f, Key == TEXT("vhool") ? 3.1f : 2.3f, FMath::RadiansToDegrees(Angle) + 180.f);
			}
		}
		else
		{
			for (const FZone* Each : Spaced(90.0, 14))
			{
				Spike(*Each, 1.7f, .7f);
			}
		}
	}
	else if (Move == TEXT("tongue"))
	{
		for (const FZone& Each : New)
		{
			Later(FMath::Max(0.f, Each.Left - .1f), [this, Place = Each.At] { if (Able()) { Lash(Body->Tip(TEXT("jaw")), World(Place, 30.f)); AshenVoice::PlayAt(this, TEXT("swing1"), World(Place), 1.2f); } });
		}
	}
	else if (Move == TEXT("frostbreath") || Move == TEXT("snapbreath") || Move == TEXT("skybreath"))
	{
		for (const FZone* Each : Spaced(150.0, 4))
		{
			Raise(TEXT("fx_ice"), EWay::Erupt, Each->At, Each->At, Each->Left, .2f, 1.4f, .7f + Each->Radius / 95.f, Turned());
		}
	}
	else if (Move == TEXT("icefall"))
	{
		for (const FZone& Each : New)
		{
			Raise(TEXT("fx_icicle"), EWay::Drop, Each.At, Each.At, FMath::Max(0.f, Each.Left - .5f), .5f, 1.f, Each.Radius * Px / 105.f, Turned());
		}
	}
	else if (Move == TEXT("burrow"))
	{
		for (const FZone& Each : New)
		{
			const int32 Many = Each.Radius > 100.f ? 9 : 1;
			for (int32 Index = 0; Index < Many; ++Index)
			{
				const double Angle = Index * UE_DOUBLE_TWO_PI / Many;
				const FVector2D Place = Many > 1 ? Each.At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (Each.Radius * .8) : Each.At;
				Raise(Show.Spike, EWay::Erupt, Place, Place, Each.Left, .15f, .8f, Many > 1 ? 1.8f : 1.4f, FMath::RadiansToDegrees(Angle));
			}
		}
	}
	else
	{
		for (const FZone* Each : Spaced(100.0, 8))
		{
			Spike(*Each, Each->Radius * Px / 115.f, .8f);
		}
	}
}

/** What a cast looks like as it begins: the boss gathers its own element, and what stands on the field for it is put up. */
void AAshenRaid::Open(FName Move)
{
	const FAshenLook Look = Hue();
	const FElementShow& Show = ShowOf(Look.Element);
	const FName Key(Def->Key);
	const FVector Limb = Key == TEXT("ash") ? Body->Tip(TEXT("sting")) : Key == TEXT("vhool") ? Body->Tip(TEXT("lu2")) : Key == TEXT("hrim") ? Body->Tip(TEXT("jaw")) : World(At, 900.f);
	FLayer In = Of_(EStuff::Motes, TEXT(""), Look, Show.Mote);
	In.Form = Ball; In.Reach = 460.f; In.Count = 150; In.Size = 9.f; In.SizeEnd = 3.f; In.Out = -520.f; In.Pull = 5.f; In.Swirl = 260.f; In.Life = .95f; In.Fall = 0.f; In.Glow = 6.f;
	Spend(In, Limb);
	FLayer Core = Of_(EStuff::Fluid, Show.Sheet, Look, Show.Smoke * .4f);
	Core.Form = Ball; Core.Reach = 40.f; Core.Count = 7; Core.Size = 60.f; Core.SizeEnd = 260.f; Core.Life = .9f; Core.Glow = 3.f; Core.Turn = 80.f;
	Spend(Core, Limb);
	if (Move == TEXT("doom"))
	{
		DoomFor = 0.f;
	}
	else if (Move == TEXT("doors"))
	{
		const FVector2D Place = At + FVector2D(FMath::Cos(Door), FMath::Sin(Door)) * 330.0;
		Raise(TEXT("fx_door"), EWay::Stand, Place, Place, 0.f, .5f, 60.f, 1.9f, FMath::RadiansToDegrees(Door) + 90.f);
		DoorSeen = Door;
	}
	else if (Move == TEXT("seeds"))
	{
		for (int32 Index = 0; Index < Seeds.Num(); ++Index)
		{
			Raise(TEXT("fx_pod"), EWay::Stand, Seeds[Index].At, Seeds[Index].At, Index * .12f, .7f, 60.f, 1.05f, FMath::FRandRange(0.f, 360.f));
			Things.Last().Seed = -1.f - Index;
		}
	}
	else if (Move == TEXT("menhirs") || Move == TEXT("deepfreeze"))
	{
		// They land with a crown of broken ground.
		for (const FSafe& Each : Safe)
		{
			Later(1.65f, [this, Place = Each.At] { Burst(Place, 80.f, 1.1f); Quake(World(Place), .9f); });
		}
	}
	else if (Move == TEXT("tower"))
	{
		for (const FSafe& Each : Safe)
		{
			Later(CastTime > 1.f ? 6.3f : 6.3f, [this, Place = Each.At] { for (int32 I = 0; I < 7; ++I) { const double A = I * .9; Raise(TEXT("fx_rock"), EWay::Erupt, Place + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 125.0, Place, 0.f, .12f, 1.2f, 1.5f, I * 51.f); } });
		}
	}
}

/** And as it ends. */
void AAshenRaid::Close(FName Move)
{
	const FAshenLook Look = Hue();
	for (FThing& Each : Things)
	{
		if (Each.Way == EWay::Stand)
		{
			Each.Holds = FMath::Min(Each.Holds, FMath::Max(0.f, Each.Age - Each.Takes));
		}
	}
	if (Move == TEXT("menhirs") || Move == TEXT("deepfreeze") || Move == TEXT("lastlight") || Move == TEXT("doom"))
	{
		// One wall of it goes out over the whole field.
		const FElementShow& Show = ShowOf(Look.Element);
		FLayer Wall = Of_(EStuff::Fluid, Show.Sheet, Look, Show.Smoke);
		Wall.Form = Ring; Wall.Reach = 170.f * Px; Wall.Count = 46; Wall.Size = 330.f; Wall.SizeEnd = 760.f; Wall.Out = 2500.f; Wall.Drag = .25f; Wall.Life = 1.2f; Wall.Up = 90.f; Wall.Glow = 2.2f; Wall.Height = 160.f;
		Spend(Wall, World(At, 120.f));
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FLayer Hoop = Of_(EStuff::Flat, TEXT("shock"), Look, 0.f);
			Hoop.Form = Disc; Hoop.Reach = 1.f; Hoop.Count = 1; Hoop.Size = 200.f; Hoop.SizeEnd = 5200.f; Hoop.Life = 1.f + Index * .2f; Hoop.Spread = 0.f; Hoop.Curl = 0.f; Hoop.Glow = 3.f - Index * .7f;
			Later(Index * .12f, [this, Hoop] { Spend(Hoop, World(At, 26.f)); });
		}
		Quake(World(HeroAt()), 1.6f);
		if (Move == TEXT("deepfreeze") || Move == TEXT("doom"))
		{
			for (int32 Index = 0; Index < 16; ++Index)
			{
				const double Angle = Index * 2.4, Far = 190.0 + Index * 24.0;
				const FVector2D Place = Within(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Far, 40);
				Raise(Show.Spike, EWay::Erupt, Place, Place, Far / 900.f, .16f, 1.2f, FMath::FRandRange(1.4f, 2.3f), Index * 77.f);
			}
		}
	}
}

/** One quarter was spared: the rest of the field is not. */
void AAshenRaid::Slam(double Spared)
{
	const FElementShow& Show = ShowOf(Hue().Element);
	for (int32 Index = 0; Index < 22; ++Index)
	{
		const double Angle = Index * 2.39996, Far = 150.0 + 21.0 * Index;
		if (FMath::Abs(FMath::FindDeltaAngleRadians(float(Angle), float(Spared))) < .62f)
		{
			continue;
		}
		const FVector2D Place = Within(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Far, 30);
		Raise(Show.Spike, EWay::Erupt, Place, Place, Far / 2600.f, .14f, .7f, FMath::FRandRange(1.5f, 2.3f), Index * 61.f);
	}
	Quake(World(HeroAt()), 1.4f);
}

void AAshenRaid::MoveThings(float DeltaSeconds)
{
	// A door that opens somewhere else is another door.
	if (Casting == TEXT("doors") && FMath::Abs(FMath::FindDeltaAngleRadians(DoorSeen, Door)) > .01f)
	{
		for (FThing& Each : Things)
		{
			if (Each.Way == EWay::Stand) { Each.Holds = 0.f; }
		}
		DoorSeen = Door;
		const FVector2D Place = At + FVector2D(FMath::Cos(Door), FMath::Sin(Door)) * 330.0;
		Raise(TEXT("fx_door"), EWay::Stand, Place, Place, 0.f, .35f, 60.f, 1.9f, FMath::RadiansToDegrees(Door) + 90.f);
	}
	if (Casting == TEXT("doom"))
	{
		// The chant gathers over its head: the longer it lasts, the greater it hangs there.
		DoomFor -= DeltaSeconds;
		if (DoomFor <= 0.f)
		{
			DoomFor = .22f;
			const float U = FMath::Clamp(CastFor / FMath::Max(CastTime, .1f), 0.f, 1.f);
			const FAshenLook Look = Hue();
			const FElementShow& Show = ShowOf(Look.Element);
			const FVector Over = World(At, 1750.f);
			FLayer Orb = Of_(EStuff::Fluid, Show.Second, Look, Show.Smoke * .3f);
			Orb.Form = Ball; Orb.Reach = 40.f + 200.f * U; Orb.Count = 4; Orb.Size = 160.f + 420.f * U; Orb.SizeEnd = 120.f + 300.f * U; Orb.Life = .6f; Orb.FadeIn = .2f; Orb.Glow = 2.f + 3.f * U; Orb.Turn = 120.f; Orb.Swirl = 200.f;
			Spend(Orb, Over);
			FLayer In = Of_(EStuff::Motes, TEXT(""), Look, Show.Mote);
			In.Form = Ring; In.Reach = 1100.f; In.Count = 26; In.Size = 10.f; In.SizeEnd = 4.f; In.Life = 1.1f; In.Out = -700.f; In.Pull = 3.f; In.Swirl = 620.f; In.Fall = 0.f; In.Glow = 6.f;
			Spend(In, Over);
			FLayer Tie = Of_(EStuff::Cord, TEXT(""), Look, Show.Cord);
			const double Angle = FMath::FRand() * UE_DOUBLE_TWO_PI;
			Tie.Form = Line; Tie.Count = 44; Tie.Size = 14.f + 20.f * U; Tie.SizeEnd = .3f; Tie.Life = .5f; Tie.Spread = 0.f; Tie.Curl = 70.f; Tie.Grain = 6.f; Tie.Glow = 3.f; Tie.Out = .25f; Tie.Turn = 1.f; Tie.Along = .7f; Tie.Wander = FMath::FRand() * 30.f;
			const FVector Foot = World(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 260.0, 10.f);
			Tie.To = Over - Foot;
			Spend(Tie, Foot);
		}
	}
	for (int32 Index = Things.Num() - 1; Index >= 0; --Index)
	{
		FThing& Each = Things[Index];
		UStaticMeshComponent* Mesh = Each.Mesh.Get();
		const float Was = Each.Age;
		Each.Age += DeltaSeconds;
		if (Each.Way == EWay::Stand && Each.Seed < 0.f)
		{
			// A seed trodden out is gone at once.
			const int32 Which = FMath::RoundToInt(-1.f - Each.Seed);
			if (!Seeds.IsValidIndex(Which) || Seeds[Which].bOut) { Each.Holds = FMath::Min(Each.Holds, FMath::Max(0.f, Each.Age - Each.Takes)); }
		}
		const float Ends = Each.Takes + Each.Holds, Sinks = Each.Way == EWay::Roll ? .2f : .45f;
		if (!Mesh || Each.Age > Ends + Sinks)
		{
			if (Mesh) { Mesh->DestroyComponent(); }
			Things.RemoveAtSwap(Index);
			continue;
		}
		if (Each.Age < 0.f)
		{
			continue;
		}
		if (Was < 0.f)
		{
			Mesh->SetVisibility(true);
		}
		const float U = FMath::Clamp(Each.Age / FMath::Max(Each.Takes, .01f), 0.f, 1.f), Gone = FMath::Clamp((Each.Age - Ends) / Sinks, 0.f, 1.f);
		const float Tall = Each.Scale * 290.f;
		switch (Each.Way)
		{
		case EWay::Erupt:
		{
			const float Up = Pop(U) * (1.f - Gone * Gone);
			// Living things sway while they stand.
			const float Sway = FMath::Sin(Each.Age * 5.f + Each.Seed * 9.f) * 4.f * U;
			Mesh->SetWorldLocationAndRotation(World(Each.To, (Up - 1.f) * Tall), FRotator(Sway, Each.Yaw, Sway * .6f));
			Mesh->SetWorldScale3D(FVector(Each.Scale * (.75f + .25f * Up), Each.Scale * (.75f + .25f * Up), Each.Scale * (.55f + .45f * Up)));
			break;
		}
		case EWay::Tear:
			Mesh->SetWorldLocation(World(Each.To, 4.f - Gone * 60.f));
			Mesh->SetWorldScale3D(FVector(Each.Scale * FMath::Max(.02f, U), Each.Scale, Each.Scale));
			break;
		case EWay::Drop:
		{
			const float High = (1.f - U * U) * 2300.f;
			Mesh->SetWorldLocation(World(Each.To, High - 25.f - Gone * Tall));
			if (U >= 1.f && Was < Each.Takes)
			{
				Quake(World(Each.To), .35f);
			}
			break;
		}
		case EWay::Roll:
		{
			const FVector2D Place = FMath::Lerp(Each.From, Each.To, double(U));
			const float Round = Each.Scale * 100.f, Hop = FMath::Abs(FMath::Sin(U * UE_PI * 2.f)) * 70.f;
			const float Turns = FVector2D::Distance(Each.From, Each.To) * Px * U / Round;
			Mesh->SetWorldLocation(World(Place, Round * .8f + Hop - Gone * Round * 2.f));
			Mesh->SetWorldRotation(FRotator(0.f, Each.Yaw, 0.f).Quaternion() * FQuat(FVector::RightVector, Turns) * FQuat(FVector(.3f, 0.f, 1.f).GetSafeNormal(), Each.Seed * 6.f));
			break;
		}
		case EWay::Surge:
		{
			// It swells, runs and falls.
			const float Rise_ = FMath::Sin(FMath::Clamp(U * 1.15f, 0.f, 1.f) * UE_PI * .62f) * (1.f - Gone);
			Mesh->SetWorldLocation(World(FMath::Lerp(Each.From, Each.To, double(U)), -12.f));
			Mesh->SetWorldScale3D(FVector(Each.Scale, Each.Scale * (.8f + .4f * U), FMath::Max(.02f, Each.Scale * 1.25f * Rise_)));
			break;
		}
		case EWay::Stand:
		{
			const float Up = Pop(U) * (1.f - Gone);
			const float Beat = Each.Seed < 0.f ? 1.f + .07f * FMath::Sin(Each.Age * (3.f + 6.f * FMath::Clamp(CastFor / FMath::Max(CastTime, .1f), 0.f, 1.f))) : 1.f;
			Mesh->SetWorldLocation(World(Each.To, (Up - 1.f) * Each.Scale * 390.f));
			Mesh->SetWorldScale3D(FVector(Each.Scale * Beat));
			break;
		}
		}
	}
}

void AAshenRaid::ClearThings()
{
	Fresh.Reset();
	for (FThing& Each : Things)
	{
		// What has not yet come does not come; what stands goes down.
		Each.Holds = Each.Age < 0.f ? -100.f : FMath::Min(Each.Holds, FMath::Max(0.f, Each.Age - Each.Takes));
	}
	LastBand = 1.0e6;
}
