#include "AshenFlow.h"

#include "AshenData.h"
#include "AshenSave.h"
#include "AshenUiOptions.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace AshenFlow
{
	/** What an element is made of. */
	struct FMatter
	{
		const TCHAR* Sheets[3];
		float Mote, Mote2;      // the material's shapes: 0 ember 1 sliver 2 shard 3 leaf 4 flake 5 drop 6 star 7 stone
		float Cord;             // 0 lightning 1 water 2 blade 3 flame or mist 4 root
		float Smoke;            // 0 all light, 1 all smoke
		float Fall, Curl, Drag, Glow;
		uint32 Hot, Cool;
	};

	const FMatter& Of(FName Element)
	{
		static const TMap<FName, FMatter> All = {
			{ TEXT("Fire"), { { TEXT("flame"), TEXT("blast"), TEXT("smoke") }, 0, 0, 3, 0.15f, -110.f, 240.f, 1.6f, 2.2f, 0xFFA040, 0xC02A06 } },
			{ TEXT("Ice"), { { TEXT("frost"), TEXT("wisp"), TEXT("gust") }, 2, 4, 3, 0.35f, 190.f, 70.f, 1.8f, 1.5f, 0xD8F6FF, 0x3A8AD0 } },
			{ TEXT("Lightning"), { { TEXT("bolt"), TEXT("blast"), TEXT("wisp") }, 1, 6, 0, 0.f, 60.f, 900.f, 3.4f, 3.4f, 0xFFF6B0, 0x7A8CFF } },
			{ TEXT("Nature"), { { TEXT("leaf"), TEXT("gust"), TEXT("wisp") }, 3, 0, 4, 0.55f, 70.f, 260.f, 1.4f, 1.3f, 0xA8E070, 0x2E6A22 } },
			{ TEXT("Death"), { { TEXT("wisp"), TEXT("smoke"), TEXT("flame") }, 0, 7, 3, 0.55f, -70.f, 280.f, 1.5f, 1.9f, 0x9AFFA8, 0x4A2070 } },
			{ TEXT("Holy"), { { TEXT("wisp"), TEXT("blast"), TEXT("gust") }, 6, 0, 3, 0.f, -60.f, 110.f, 1.7f, 2.2f, 0xFFF2C0, 0xE0A030 } },
			{ TEXT("Water"), { { TEXT("splash"), TEXT("wisp"), TEXT("gust") }, 5, 5, 1, 0.5f, 620.f, 90.f, 0.7f, 1.3f, 0xBCE6FF, 0x1A5CB0 } },
			{ TEXT("Earth"), { { TEXT("smoke"), TEXT("blast"), TEXT("gust") }, 7, 7, 4, 0.9f, 900.f, 60.f, 0.8f, 1.0f, 0xD8B07A, 0x5A3E24 } },
			{ TEXT("Wind"), { { TEXT("gust"), TEXT("wisp"), TEXT("leaf") }, 1, 3, 3, 0.35f, -20.f, 480.f, 1.6f, 1.4f, 0xE6FFF6, 0x6AA89A } },
			{ TEXT("Blade"), { { TEXT("gust"), TEXT("wisp"), TEXT("blast") }, 1, 2, 2, 0.1f, 520.f, 60.f, 1.6f, 2.2f, 0xFFFFFF, 0x7A90B8 } },
			{ TEXT("Shadow"), { { TEXT("smoke"), TEXT("wisp"), TEXT("gust") }, 0, 2, 3, 0.9f, -40.f, 320.f, 1.7f, 1.6f, 0xB07AF0, 0x1A0E2C } },
			{ TEXT("Primal"), { { TEXT("flame"), TEXT("gust"), TEXT("blast") }, 0, 7, 3, 0.35f, -30.f, 260.f, 1.6f, 1.9f, 0xFFB060, 0x9A2412 } },
			{ TEXT("Arcane"), { { TEXT("wisp"), TEXT("bolt"), TEXT("frost") }, 6, 2, 0, 0.12f, -20.f, 360.f, 2.f, 2.4f, 0xA8D0FF, 0x7A3AE0 } } };
		const FMatter* Found = All.Find(Element);
		return Found ? *Found : All[TEXT("Arcane")];
	}

	FLinearColor Shade(uint32 Code) { return FLinearColor(FColor((Code >> 16) & 255, (Code >> 8) & 255, Code & 255)); }

	/** What a skill's name says of how it moves. */
	enum EHint : uint32
	{
		Whirls = 1, Cuts = 2, Stands = 4, Written = 8, Binds = 16, Flowers = 32, Haunts = 64, Calls = 128, Rains = 256, Drinks = 512, Falls = 1024, Flies = 2048, Swarms = 4096, Breaks = 8192, Shines = 16384, Burns = 32768, Freezes = 65536
	};

	uint32 Hints(const FString& Name)
	{
		struct FSays { uint32 Key; TArray<const TCHAR*> Value; };
		static const FSays Words[] = {
			{ Whirls, { TEXT("Whirl"), TEXT("Cyclone"), TEXT("Tornado"), TEXT("Spin"), TEXT("Tempest"), TEXT("Hurricane"), TEXT("Maelstrom"), TEXT("Squall"), TEXT("Storm"), TEXT("Tailwind"), TEXT("Dance"), TEXT("Undertow"), TEXT("Rift"), TEXT("Unravel") } },
			{ Cuts, { TEXT("Slash"), TEXT("Cut"), TEXT("Edge"), TEXT("Cleav"), TEXT("Kni"), TEXT("Shear"), TEXT("Blade"), TEXT("Rend"), TEXT("Claw"), TEXT("Swipe"), TEXT("Lacerat"), TEXT("Stab"), TEXT("Fang"), TEXT("Execution"), TEXT("Assassin"), TEXT("Garrote"), TEXT("Harvest"), TEXT("Axe") } },
			{ Stands, { TEXT("Totem"), TEXT("Wall"), TEXT("Fortress"), TEXT("Bastion"), TEXT("Bulwark"), TEXT("Pillar"), TEXT("Tomb"), TEXT("Prison"), TEXT("Sanctuary"), TEXT("Tree"), TEXT("Grove"), TEXT("Hall"), TEXT("Rod"), TEXT("Guard") } },
			{ Written, { TEXT("Rune"), TEXT("Runic"), TEXT("Seal"), TEXT("Sigil"), TEXT("Hex"), TEXT("Mark"), TEXT("Brand"), TEXT("Curse"), TEXT("Sentence"), TEXT("Verdict"), TEXT("Oath"), TEXT("Phylactery"), TEXT("Pact"), TEXT("Trap") } },
			{ Binds, { TEXT("Root"), TEXT("Vine"), TEXT("Thorn"), TEXT("Entangl"), TEXT("Snare"), TEXT("Shackle"), TEXT("Chain"), TEXT("Grasp"), TEXT("Grip"), TEXT("Bind"), TEXT("Fetter"), TEXT("Strangl"), TEXT("Bond"), TEXT("Bramble"), TEXT("Lash") } },
			{ Flowers, { TEXT("Bloom"), TEXT("Lily"), TEXT("Blossom"), TEXT("Rose"), TEXT("Growth"), TEXT("Lotus"), TEXT("Verdant"), TEXT("Rejuven"), TEXT("Halo"), TEXT("Aurora") } },
			{ Haunts, { TEXT("Soul"), TEXT("Spirit"), TEXT("Ghost"), TEXT("Wraith"), TEXT("Phantom"), TEXT("Shade"), TEXT("Spectral"), TEXT("Wail"), TEXT("Grave"), TEXT("Dead"), TEXT("Death"), TEXT("Haunt"), TEXT("Veil"), TEXT("Night") } },
			{ Calls, { TEXT("Roar"), TEXT("Cry"), TEXT("Shout"), TEXT("Bellow"), TEXT("Chant"), TEXT("Song"), TEXT("Hymn"), TEXT("Drum"), TEXT("Verse"), TEXT("Ballad"), TEXT("Call"), TEXT("Taunt"), TEXT("Pulse"), TEXT("Wave"), TEXT("Echo"), TEXT("Crescendo"), TEXT("Chorus"), TEXT("Ringing"), TEXT("Saga"), TEXT("Dirge") } },
			{ Rains, { TEXT("Rain"), TEXT("Hail"), TEXT("Blizzard"), TEXT("Downpour"), TEXT("Barrage"), TEXT("Volley"), TEXT("Avalanche"), TEXT("Landslide"), TEXT("Rockfall"), TEXT("Flood") } },
			{ Drinks, { TEXT("Leech"), TEXT("Drain"), TEXT("Siphon"), TEXT("Drown"), TEXT("Void"), TEXT("Oblivion"), TEXT("Eclipse"), TEXT("Abyss"), TEXT("Tide"), TEXT("Whirlpool"), TEXT("Depths"), TEXT("Devour"), TEXT("Focus") } },
			{ Falls, { TEXT("Meteor"), TEXT("Fall"), TEXT("Doom"), TEXT("Hammer"), TEXT("Judg"), TEXT("Smite"), TEXT("Skysplitter"), TEXT("Cataclysm"), TEXT("Heaven"), TEXT("Descent"), TEXT("Crush"), TEXT("Slam"), TEXT("Anvil") } },
			{ Flies, { TEXT("Lance"), TEXT("Arrow"), TEXT("Dart"), TEXT("Shot"), TEXT("Spear"), TEXT("Spike"), TEXT("Trident"), TEXT("Pierc"), TEXT("Ray"), TEXT("Charge"), TEXT("Rush"), TEXT("Leap"), TEXT("Quick") } },
			{ Swarms, { TEXT("Swarm"), TEXT("Spore"), TEXT("Cloud"), TEXT("Plague"), TEXT("Miasma"), TEXT("Pestilence"), TEXT("Mist"), TEXT("Smoke"), TEXT("Rot"), TEXT("Blight"), TEXT("Poison"), TEXT("Fester"), TEXT("Wither"), TEXT("Fungal"), TEXT("Bile") } },
			{ Breaks, { TEXT("Quake"), TEXT("Tremor"), TEXT("Stomp"), TEXT("Shatter"), TEXT("Smash"), TEXT("Fissure"), TEXT("Sunder"), TEXT("Break"), TEXT("Boulder"), TEXT("Stone"), TEXT("Rock"), TEXT("Stampede"), TEXT("Seismic"), TEXT("Bone") } },
			{ Shines, { TEXT("Light"), TEXT("Radiant"), TEXT("Halo"), TEXT("Divine"), TEXT("Sacred"), TEXT("Hallow"), TEXT("Bless"), TEXT("Star"), TEXT("Sun"), TEXT("Moon"), TEXT("Seraph"), TEXT("Angel"), TEXT("Flash"), TEXT("Purif") } },
			{ Burns, { TEXT("Fire"), TEXT("Flame"), TEXT("Ember"), TEXT("Blaz"), TEXT("Burn"), TEXT("Searing"), TEXT("Phoenix"), TEXT("Inferno"), TEXT("Kindl"), TEXT("Ignite"), TEXT("Combust"), TEXT("Pyre"), TEXT("Cauter"), TEXT("Coal"), TEXT("Forge"), TEXT("Hearth") } },
			{ Freezes, { TEXT("Frost"), TEXT("Ice"), TEXT("Glaci"), TEXT("Rime"), TEXT("Winter"), TEXT("Chill"), TEXT("Frozen"), TEXT("Freez") } } };
		uint32 Out = 0;
		for (const FSays& Each : Words)
		{
			for (const TCHAR* Word : Each.Value)
			{
				if (Name.Contains(Word))
				{
					Out |= Each.Key;
					break;
				}
			}
		}
		return Out;
	}

	/** What a struck blow looks like: always one mark for one hit. */
	enum class EBlow : uint8 { Cut, Wide, Over, Thrust, Bash, Claws, Front, Lash, Touch };

	EBlow BlowOf(const FString& Name, float Cone)
	{
		struct FSays { EBlow Blow; TArray<const TCHAR*> Words; };
		static const FSays Says[] = {
			{ EBlow::Touch, { TEXT("Touch"), TEXT("Curse"), TEXT("Mana Rend"), TEXT("Spellbreak"), TEXT("Pickpocket"), TEXT("Gamble") } },
			{ EBlow::Lash, { TEXT("Lash"), TEXT("Whip") } },
			{ EBlow::Front, { TEXT("Wave"), TEXT("Riptide"), TEXT("Flood"), TEXT("Fissure"), TEXT("Gust"), TEXT("Gale"), TEXT("Verse"), TEXT("Chant"), TEXT("Shatter"), TEXT("quake") } },
			{ EBlow::Thrust, { TEXT("Stab"), TEXT("Fang"), TEXT("Assassin"), TEXT("Thrust"), TEXT("Parry"), TEXT("Poison"), TEXT("Garrote"), TEXT("Lucky"), TEXT("Pierc") } },
			{ EBlow::Bash, { TEXT("Bash"), TEXT("Slam"), TEXT("Fist"), TEXT("Provoking"), TEXT("Flashpoint"), TEXT("Cauter") } },
			{ EBlow::Claws, { TEXT("Claw"), TEXT("Swipe"), TEXT("Lacerat"), TEXT("Maul") } },
			{ EBlow::Over, { TEXT("Execution"), TEXT("Sunder"), TEXT("Crush"), TEXT("Skysplitter"), TEXT("Judg"), TEXT("Verdict"), TEXT("Smite"), TEXT("Hammer"), TEXT("Strike"), TEXT("Iron Cleave"), TEXT("Totem") } },
			{ EBlow::Wide, { TEXT("Sweep"), TEXT("Cleav"), TEXT("Arc") } } };
		for (const FSays& Each : Says)
		{
			for (const TCHAR* Word : Each.Words)
			{
				if (Name.Contains(Word))
				{
					return Each.Blow;
				}
			}
		}
		return Cone != 0.f && Cone < 0.35f ? EBlow::Wide : EBlow::Cut;
	}

	/** Which of its own element and kind a skill is: two alike never have the same number. */
	int32 Place(FName Skill, const TMap<FName, FAshenTreeRow>& Tree)
	{
		static TMap<FName, int32> Kept;
		if (Kept.IsEmpty())
		{
			TArray<FName> Ids;
			Tree.GetKeys(Ids);
			Ids.Sort([](const FName& A, const FName& B) { return A.Compare(B) < 0; });
			TMap<FString, int32> Next;
			for (const FName& Id : Ids)
			{
				Kept.Add(Id, Next.FindOrAdd(Tree[Id].Element + TEXT("/") + Tree[Id].Kind)++);
			}
		}
		return Kept.FindRef(Skill);
	}

	FString FLayer::Sign() const
	{
		return FString::Printf(TEXT("%d%s.%d.f%.0f.m%.0f.s%d.p%d.g%d.d%.1f|"), int32(Stuff), Stuff == EStuff::Motes || Stuff == EStuff::Cord ? TEXT("") : Sheet, int32(Form), Folds, Mode * 4.f,
			FMath::RoundToInt(Swirl / 90.f), FMath::RoundToInt(Pull), FMath::RoundToInt(Up / 120.f), Delay);
	}

	bool Ready()
	{
		static bool bLooked = false, bHave = false;
		if (!bLooked)
		{
			bLooked = true;
			bHave = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/AshenDescent/Effects/Spell/NS_FlowMotes.NS_FlowMotes"), nullptr, LOAD_NoWarn | LOAD_Quiet)
				&& LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/AshenDescent/Effects/Spell/NS_FlowCord.NS_FlowCord"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return bHave;
	}

	UNiagaraComponent* Spawn(UWorld* World, USceneComponent* On, const FVector& At, const FLayer& Layer)
	{
		static TMap<FString, TStrongObjectPtr<UNiagaraSystem>> Kept;
		static const TCHAR* Names[] = { TEXT("Motes"), TEXT("Fluid"), TEXT("Flat"), TEXT("Cord") };
		const bool bSheet = Layer.Stuff == EStuff::Fluid || Layer.Stuff == EStuff::Flat;
		const FString Name = FString(TEXT("NS_Flow")) + Names[int32(Layer.Stuff)];
		TStrongObjectPtr<UNiagaraSystem>& System = Kept.FindOrAdd(Name);
		if (!System.IsValid())
		{
			System.Reset(LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Effects/Spell/%s.%s"), *Name, *Name)));
		}
		if (!System.IsValid() || !World)
		{
			return nullptr;
		}
		const FVector Where = At + Layer.Offset;
		UNiagaraComponent* Made = On ? UNiagaraFunctionLibrary::SpawnSystemAttached(System.Get(), On, NAME_None, Where, Layer.Way, EAttachLocation::KeepWorldPosition, true, false, ENCPoolMethod::None)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System.Get(), Where, Layer.Way, FVector::OneVector, true, false, ENCPoolMethod::None);
		if (!Made)
		{
			return nullptr;
		}
		if (bSheet)
		{
			static TMap<FString, TStrongObjectPtr<UMaterialInterface>> Sheets;
			TStrongObjectPtr<UMaterialInterface>& Skin = Sheets.FindOrAdd(Layer.Sheet);
			if (!Skin.IsValid())
			{
				Skin.Reset(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Effects/Flow/MI_Fx_%s.MI_Fx_%s"), Layer.Sheet, Layer.Sheet)));
			}
			Made->SetVariableMaterial(TEXT("User.Skin"), Skin.Get());
		}
		const float Many = Layer.Stuff == EStuff::Cord ? 1.f : AshenUi::Choices().Particles;
		Made->SetVariableVec4(TEXT("User.A"), FVector4(Layer.Reach, Layer.Height, float(Layer.Form), Layer.Folds));
		Made->SetVariableVec4(TEXT("User.B"), FVector4(Layer.Out, Layer.Up, Layer.Along, Layer.Swirl));
		Made->SetVariableVec4(TEXT("User.C"), FVector4(Layer.Drag, Layer.Fall, Layer.Curl, Layer.Grain));
		Made->SetVariableVec4(TEXT("User.D"), FVector4(Layer.Size, Layer.SizeEnd, Layer.Stretch, Layer.Turn));
		Made->SetVariableVec4(TEXT("User.E"), FVector4(Layer.Life, Layer.Spread, Layer.FadeIn, Layer.Flicker));
		Made->SetVariableVec4(TEXT("User.G"), FVector4(Layer.Pull, Layer.Wander, Layer.Speed, Layer.Mode));
		Made->SetVariableVec3(TEXT("User.To"), Layer.To);
		FLinearColor Hot = Layer.Hot, Cool = Layer.Cool;
		Hot.A = Layer.Glow;
		Cool.A = FMath::Max(1.f, Layer.Glow * 0.35f * (1.f - FMath::Clamp(Layer.Mode, 0.f, 1.f)));
		Made->SetVariableLinearColor(TEXT("User.Hot"), Hot);
		Made->SetVariableLinearColor(TEXT("User.Cool"), Cool);
		Made->SetVariableInt(TEXT("User.Count"), Layer.Count ? FMath::Max(1, FMath::RoundToInt(Layer.Count * Many)) : 0);
		Made->SetVariableFloat(TEXT("User.Rate"), Layer.Rate * Many);
		Made->SetVariableFloat(TEXT("User.Flow"), FMath::Max(Layer.Flow, 0.02f));
		// Smoke is laid down before the light in it.
		Made->TranslucencySortPriority = Layer.Stuff == EStuff::Flat ? -1 : Layer.Stuff == EStuff::Fluid ? 0 : 1;
		Made->Activate(true);
		return Made;
	}

	TArray<FLayer> Compose(EAshenSpell Spell, const FAshenLook& Look, float Reach, float Duration, const FVector& To)
	{
		const FAshenTreeRow* Skill = Look.Tree && !Look.Skill.IsNone() ? Look.Tree->Find(Look.Skill) : nullptr;
		const FMatter& Matter = Of(Look.Element);
		const uint32 Hint = Skill ? Hints(Skill->DisplayName) : 0;
		const int32 Nth = Skill ? Place(Look.Skill, *Look.Tree) : 0;
		// A skill always looks like itself: chance only decides which way it leans.
		FRandomStream Chance(Skill ? GetTypeHash(Look.Skill.ToString()) : GetTypeHash(Look.Element.ToString()));
		auto Between = [&Chance](float A, float B) { return Chance.FRandRange(A, B); };

		// Its own tint within the element's.
		auto Lean = [](const FLinearColor& Colour, float Hue, float Light)
		{
			FLinearColor Turned = Colour.LinearRGBToHSV();
			Turned.R = FMath::Fmod(Turned.R + Hue + 360.f, 360.f);
			Turned.B *= Light;
			return Turned.HSVToLinearRGB();
		};
		const float Hue = Skill ? ((Nth % 5) - 2) * 6.f + Between(-2.f, 2.f) : 0.f;
		FLinearColor Hot = Lean(Shade(Matter.Hot), Hue, 1.f), Cool = Lean(Shade(Matter.Cool), Hue * 1.6f, 1.f);
		// Bosses bring colours of their own.
		const bool bTinted = Look.bTinted || !Look.Main.Equals(FAshenLook::Of(Look.Element).Main, 0.02f);
		if (bTinted)
		{
			Hot = Look.Main;
			Cool = Look.Second * 0.5f;
		}
		if ((Hint & Burns) && Look.Element != TEXT("Fire")) { Cool = FMath::Lerp(Cool, Shade(0xD03A08), 0.6f); }
		if ((Hint & Freezes) && Look.Element != TEXT("Ice")) { Hot = FMath::Lerp(Hot, Shade(0xD8F6FF), 0.6f); }
		if ((Hint & Shines) && Look.Element != TEXT("Holy")) { Hot = FMath::Lerp(Hot, Shade(0xFFF6D8), 0.55f); }

		const TCHAR* Main = Matter.Sheets[0];
		const TCHAR* Other = Matter.Sheets[1 + Nth % 2];
		if (Hint & (Haunts | Swarms)) { Other = TEXT("wisp"); }
		if (Hint & Burns) { Other = TEXT("flame"); }
		if (Hint & Freezes) { Other = TEXT("frost"); }
		if (Hint & Whirls) { Other = TEXT("gust"); }
		if (Hint & Breaks) { Other = TEXT("blast"); }

		// The form comes from the name; where the name says nothing, from its place in the row, so that neighbours differ.
		static const EForm Free[] = { Ring, Arms, Petals, Posts, Figure, Helix, Fan, Cage, Disc };
		EForm Form = Hint & Written ? Figure : Hint & Flowers ? Petals : Hint & Stands ? (Nth % 2 ? Cage : Posts) : Hint & Whirls ? (Nth % 2 ? Helix : Arms) : Hint & Binds ? Cage : Hint & Breaks ? Posts
			: Hint & Cuts ? Arms : Hint & Flies ? Fan : Hint & Calls ? Ring : Hint & (Swarms | Rains) ? Disc : Free[Nth % UE_ARRAY_COUNT(Free)];
		// Three to eleven folds. A row's neighbours never share a count, and neither do those nine places on.
		const float Folds = Skill ? 3.f + (Nth * 4 + Nth / 9) % 9 : 6.f;
		const float Way = Nth % 2 ? -1.f : 1.f;
		const float Whirl = (Hint & Whirls ? 260.f : Hint & (Haunts | Drinks) ? 120.f : (Nth % 3) * 45.f) * Way;
		const float Mote = Nth % 3 == 2 ? Matter.Mote2 : Matter.Mote;
		const int32 Beats = Hint & Calls ? 3 : Hint & Breaks ? 2 : 1 + (Nth / 3) % 2;
		const float Quick = Between(0.85f, 1.2f);
		const float Bulk = Between(0.88f, 1.15f);

		TArray<FLayer> Out;
		auto Add = [&](EStuff Stuff, const TCHAR* Sheet) -> FLayer&
		{
			FLayer& Layer = Out.AddDefaulted_GetRef();
			Layer.Stuff = Stuff;
			Layer.Sheet = Sheet;
			Layer.Hot = Hot;
			Layer.Cool = Cool;
			Layer.Glow = Matter.Glow;
			Layer.Curl = Matter.Curl;
			Layer.Drag = Matter.Drag;
			Layer.Folds = Folds;
			Layer.Way = Look.Way;
			Layer.Mode = Stuff == EStuff::Motes ? Mote : Stuff == EStuff::Cord ? Matter.Cord : Matter.Smoke;
			if (Stuff == EStuff::Motes)
			{
				Layer.Fall = Matter.Fall;
				Layer.Stretch = Mote == 1.f ? 1.6f : Mote == 0.f || Mote == 5.f ? 0.45f : 0.f;
				Layer.Glow *= 1.5f;
			}
			else
			{
				Layer.Fall = Matter.Fall * 0.12f;
				Layer.Curl *= 0.4f;
				Layer.Turn = 40.f * Way;
			}
			return Layer;
		};
		/** Light thrown out: the smallest pieces of anything. */
		auto Spray = [&](int32 Count, float Size, float Speed, float Life) -> FLayer&
		{
			FLayer& Layer = Add(EStuff::Motes, TEXT(""));
			Layer.Count = Count;
			Layer.Size = Size * (Mote >= 2.f && Mote != 5.f ? 1.9f : 1.f);
			Layer.SizeEnd = Layer.Size * (Mote >= 2.f ? 0.55f : 0.15f);
			Layer.Out = Speed;
			Layer.Life = Life;
			return Layer;
		};
		auto Cloud = [&](const TCHAR* Sheet, int32 Count, float Size, float SizeEnd, float Life) -> FLayer&
		{
			FLayer& Layer = Add(EStuff::Fluid, Sheet);
			Layer.Count = Count;
			Layer.Size = Size;
			Layer.SizeEnd = SizeEnd;
			Layer.Life = Life;
			Layer.Spread = 0.3f;
			return Layer;
		};
		auto Wave = [&](const TCHAR* Sheet, float From, float Wide, float Life, float Delay) -> FLayer&
		{
			FLayer& Layer = Add(EStuff::Flat, Sheet);
			Layer.Count = 1;
			Layer.Form = Disc;
			Layer.Reach = 1.f;
			Layer.Size = From;
			Layer.SizeEnd = Wide;
			Layer.Life = Life;
			Layer.Spread = 0.f;
			Layer.Delay = Delay;
			Layer.Curl = Layer.Fall = 0.f;
			Layer.Turn = 25.f * Way;
			return Layer;
		};
		auto Cord = [&](EForm Shape, float Wide, float Life, float Stray) -> FLayer&
		{
			FLayer& Layer = Add(EStuff::Cord, TEXT(""));
			Layer.Form = Shape;
			Layer.Count = 44;
			Layer.Size = Wide;
			Layer.SizeEnd = 0.4f;
			Layer.Life = Life;
			Layer.Spread = 0.f;
			Layer.Curl = Stray;
			Layer.Grain = Matter.Cord == 0.f ? 9.f : 5.f;
			Layer.Flicker = Matter.Cord == 0.f ? 22.f : 0.f;
			Layer.Wander = Out.Num() * 1.7f + Nth;
			Layer.Turn = Way;
			Layer.Glow *= Matter.Cord == 0.f ? 1.3f : 0.75f;
			Layer.FadeIn = 0.03f;
			// A cord's own second numbers: how small a ring starts, and how much thinner it gets along itself.
			Layer.Out = 0.25f;
			return Layer;
		};
		// Cords stand on their own feet where the skill's form is made of lines.
		const bool bJagged = Matter.Cord == 0.f;
		auto Strands = [&](int32 Many, float Far, float Tall, float Wide, float Life)
		{
			for (int32 Index = 0; Index < Many; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / Many + Nth * 0.4f;
				// Lightning leaps about; everything else runs out in one easy bend.
				FLayer& Layer = Cord(Line, bJagged ? Wide : Wide * 1.6f, Life, bJagged ? Far * 0.10f + 8.f : Far * 0.035f + 3.f);
				Layer.Grain = bJagged ? 9.f : 2.2f + 0.3f * (Nth % 5);
				const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
				if (Hint & (Binds | Stands))
				{
					// Up from the ground and over: a cage closing.
					Layer.Offset = Dir * Far;
					Layer.To = -Dir * Far * 0.75f + FVector(0.f, 0.f, Tall);
				}
				else
				{
					Layer.To = Dir * Far + FVector(0.f, 0.f, Tall * 0.3f);
				}
				Layer.Along = 0.7f;
			}
		};

		const bool bBolt = Matter.Cord == 0.f;
		const FString Called = Skill ? Skill->DisplayName : FString();
		const bool bSteel = Look.Element == TEXT("Blade") || (Hint & Cuts && Look.Element == TEXT("Shadow"));
		const float Side = (Look.Beat + Nth) % 2 ? -1.f : 1.f;
		/** One edge travelling along an arc, with its own soft wake: however many layers, the eye sees a single cut. */
		auto Edge = [&](float R, float Wide, float Round, const FRotator& Lean_, float Life) -> void
		{
			const FRotator Turned = (Look.Way.Quaternion() * Lean_.Quaternion()).Rotator();
			FLayer& Wake = Cord(Sweep, Wide * 1.75f, Life * 1.35f, 0.f);
			Wake.Reach = R * 0.96f; Wake.Folds = Round; Wake.Mode = bSteel ? 2.f : Matter.Cord == 4.f ? 3.f : FMath::Max(Matter.Cord, 1.f); Wake.Pull = 0.95f; Wake.SizeEnd = 1.25f; Wake.Glow *= bSteel ? 0.35f : 0.8f; Wake.Way = Turned; Wake.Turn = Side; Wake.Flicker = 0.f;
			FLayer& Keen = Cord(Sweep, Wide, Life, 0.f);
			Keen.Reach = R; Keen.Folds = Round; Keen.Mode = 2.f; Keen.Pull = 0.55f; Keen.SizeEnd = 0.8f; Keen.Glow *= 1.35f; Keen.Way = Turned; Keen.Turn = Side; Keen.Flicker = 0.f;
			Keen.Hot = FMath::Lerp(Hot, FLinearColor::White, 0.45f);
		};
		/** Loose bits carried the way the blow went. */
		auto Shed = [&](float R, float Round, const FRotator& Lean_, int32 Count) -> FLayer&
		{
			FLayer& Bits = Spray(Count, 3.4f, 120.f * Quick, 0.42f);
			Bits.Form = Sweep; Bits.Reach = R; Bits.Folds = Round; Bits.Swirl = 420.f * Side; Bits.Way = (Look.Way.Quaternion() * Lean_.Quaternion()).Rotator(); Bits.Up = 20.f;
			return Bits;
		};
		/** Dust or spray kicked up low, for what lands heavily. */
		auto Dust = [&](const FVector& At, float R, int32 Count) -> FLayer&
		{
			FLayer& Puff = Cloud(TEXT("smoke"), Count, R * 0.35f, R * 0.95f, 0.85f);
			Puff.Form = Ring; Puff.Reach = R * 0.3f; Puff.Out = R * 1.1f; Puff.Drag = 3.f; Puff.Mode = 0.95f; Puff.Glow = 0.8f; Puff.Hot = Shade(0xB8A488); Puff.Cool = Shade(0x5A4A38); Puff.Offset = At; Puff.Up = 30.f;
			return Puff;
		};
		const FVector Ahead = Look.Way.Vector();
		switch (Spell)
		{
		case EAshenSpell::HitSpark:
		{
			const float Big = Reach > 0.f ? FMath::Clamp(Reach / 90.f, 0.8f, 2.2f) : 1.f;
			FLayer& Bits = Spray(FMath::RoundToInt(20 * Big), 3.6f * Big, 330.f * Big, 0.35f);
			Bits.Reach = 12.f; Bits.Mode = 1.f; Bits.Stretch = 1.5f; Bits.Fall = 500.f; Bits.Up = 60.f; Bits.Curl = 40.f;
			if (Look.Skill.IsNone() && !bTinted && Look.Element == TEXT("Arcane"))
			{
				Bits.Hot = Shade(0xFFE6B0);
				Bits.Cool = Shade(0xFF7A2A);
			}
			FLayer& Puff = Cloud(TEXT("shock"), 1, 30.f * Big, 105.f * Big, 0.22f);
			Puff.Hot = Bits.Hot; Puff.Cool = Bits.Cool; Puff.Reach = 1.f; Puff.Mode = 0.f; Puff.Glow = 2.2f;
			break;
		}
		case EAshenSpell::BlockClang:
		{
			FLayer& Bits = Spray(46, 3.4f, 420.f, 0.5f);
			Bits.Mode = 1.f; Bits.Stretch = 1.8f; Bits.Fall = 900.f; Bits.Up = 120.f; Bits.Reach = 8.f; Bits.Hot = Shade(0xFFE9B0); Bits.Cool = Shade(0xFF8A20);
			FLayer& Ring_ = Cloud(TEXT("shock"), 1, 20.f, 150.f, 0.25f);
			Ring_.Hot = Bits.Hot; Ring_.Cool = Bits.Cool; Ring_.Mode = 0.f; Ring_.Reach = 1.f;
			break;
		}
		case EAshenSpell::CastFlash:
		{
			// Drawn in to the hand, then let go.
			FLayer& In = Spray(34, 3.2f, -120.f, 0.35f);
			In.Reach = 46.f; In.Pull = 14.f; In.Swirl = Whirl * 0.6f; In.Fall = 0.f; In.Curl *= 0.4f;
			FLayer& Glow = Cloud(Main, 3, 34.f * Bulk, 60.f, 0.4f);
			Glow.Reach = 6.f; Glow.Out = 20.f;
			break;
		}
		case EAshenSpell::FireTrail:
		case EAshenSpell::ShotTrail:
		{
			const float Lasts = FMath::Max(Duration, 0.5f);
			if (bSteel && !(Hint & Swarms))
			{
				FLayer& Glint = Spray(0, 6.f, 0.f, 0.22f);
				Glint.Rate = 90.f; Glint.Flow = Lasts; Glint.Reach = 1.5f; Glint.Mode = 1.f; Glint.Fall = 0.f; Glint.Curl = 0.f; Glint.SizeEnd = 1.f;
				FLayer& Air = Cloud(TEXT("gust"), 0, 14.f, 26.f, 0.3f);
				Air.Rate = 30.f; Air.Flow = Lasts; Air.Reach = 2.f; Air.Glow *= 0.5f;
				break;
			}
			FLayer& Body = Cloud(Main, 0, 46.f * Bulk, Hint & Swarms ? 58.f : 14.f, 0.42f);
			Body.Rate = 46.f; Body.Flow = Lasts; Body.Reach = 5.f; Body.Out = 14.f; Body.Swirl = 0.f; Body.Speed = 1.3f;
			FLayer& Bits = Spray(0, 4.2f, 45.f, 0.6f);
			Bits.Rate = 90.f; Bits.Flow = Lasts; Bits.Form = Nth % 2 ? Ring : Ball; Bits.Reach = 9.f + (Nth % 4) * 4.f; Bits.Swirl = Whirl * 0.5f;
			Bits.Way = Look.Way + FRotator(90.f, 0.f, 0.f);
			if (Nth % 3 != 1 || (Hint & (Haunts | Swarms | Burns)))
			{
				FLayer& Wake = Cloud(Other, 0, 26.f, 74.f * Bulk, 0.75f);
				Wake.Rate = 16.f; Wake.Flow = Lasts; Wake.Reach = 8.f; Wake.Mode = FMath::Max(Wake.Mode, 0.4f); Wake.Glow *= 0.5f;
			}
			break;
		}
		case EAshenSpell::FireBurst:
		case EAshenSpell::ShotBurst:
		{
			// Where a shot lands: a heart, what flies out of it, and one trait of the element's own.
			const float R = (Reach > 0.f ? Reach : 95.f) * Bulk;
			if (!bSteel)
			{
				FLayer& Heart = Cloud(Main, 3, R * 0.5f, R * 1.25f, 0.42f);
				Heart.Reach = R * 0.08f; Heart.Out = R * 0.35f;
			}
			FLayer& Bits = Spray(bSteel ? 26 : 48, 4.2f, R * 3.6f * Quick, 0.5f);
			Bits.Reach = R * 0.1f; Bits.Up = 70.f; Bits.Swirl = Whirl * 0.4f;
			if (Form == Petals || Form == Figure) { Bits.Form = Form; Bits.Reach = R * 0.5f; Bits.Way = FRotator(Between(-30.f, 30.f), Between(0.f, 360.f), 0.f); }
			if (bBolt) { Strands(2 + Nth % 2, R * 1.1f, R * 0.5f, 6.f, 0.22f); }
			else if (Hint & Binds) { Strands(3, R * 0.8f, R * 0.7f, 6.f, 0.5f); }
			else if (Look.Element == TEXT("Earth") || (Hint & (Breaks | Falls))) { Dust(FVector(0.f, 0.f, -45.f), R, 6); }
			else if (Look.Element == TEXT("Ice")) { Wave(TEXT("frost"), R * 0.5f, R * 1.9f, 0.7f, 0.f).Offset = FVector(0.f, 0.f, -60.f); }
			else if (!bSteel && Nth % 3 == 0) { FLayer& Ring_ = Cloud(TEXT("shock"), 1, R * 0.3f, R * 1.7f, 0.26f); Ring_.Reach = 1.f; Ring_.Mode = 0.f; Ring_.Glow *= 0.7f; }
			break;
		}
		case EAshenSpell::Slash:
		{
			// The name says what kind of blow it is; each hit leaves one mark, and the next hit of a series comes from the other side.
			const float R = FMath::Max(Reach, 90.f);
			const EBlow Blow = Skill ? BlowOf(Called, Skill->Numbers.FindRef(TEXT("cone"))) : EBlow(FMath::Clamp(Look.Blow, 0, 8));
			const float Leans[] = { -24.f, 16.f, 32.f, -8.f, 24.f, -34.f };
			const float Lean_ = Leans[(Nth + Look.Beat * 2) % UE_ARRAY_COUNT(Leans)] * Side;
			switch (Blow)
			{
			case EBlow::Cut:
			case EBlow::Wide:
			{
				const bool bWide = Blow == EBlow::Wide;
				const float Round = bWide ? 3.2f + 0.15f * (Nth % 3) : 2.0f + 0.12f * (Nth % 4);
				const FRotator Tilt(0.f, 0.f, bWide ? Lean_ * 0.3f : Lean_);
				Edge(R, (bWide ? 52.f : 42.f) * Bulk, Round, Tilt, bWide ? 0.40f : 0.32f);
				Shed(R, Round, Tilt, bWide ? 34 : 22);
				break;
			}
			case EBlow::Over:
			{
				// Down from overhead, and into the ground.
				const FRotator Tilt(0.f, 0.f, 90.f + Lean_ * 0.3f);
				Edge(R * 1.05f, 54.f * Bulk, 2.5f, Tilt, 0.34f);
				if (!bSteel)
				{
					FLayer& Heart = Cloud(Main, 5, 40.f, 120.f * Bulk, 0.5f);
					Heart.Reach = 14.f; Heart.Out = 90.f; Heart.Offset = Ahead * R * 0.75f + FVector(0.f, 0.f, -60.f); Heart.Delay = 0.12f; Heart.Up = 60.f;
				}
				FLayer& Bits = Spray(40, 4.f, 210.f, 0.6f);
				Bits.Form = Ring; Bits.Reach = 16.f; Bits.Up = 260.f; Bits.Fall = FMath::Max(Bits.Fall, 500.f); Bits.Offset = Ahead * R * 0.75f + FVector(0.f, 0.f, -70.f); Bits.Delay = 0.12f;
				FLayer& Under = Wave(TEXT("shock"), 50.f, R * 1.7f, 0.42f, 0.12f);
				Under.Offset = Ahead * R * 0.75f + FVector(0.f, 0.f, -82.f);
				if (Hint & (Breaks | Falls)) { Dust(Under.Offset, R * 0.8f, 6).Delay = 0.12f; }
				break;
			}
			case EBlow::Thrust:
			{
				// A straight line of light with a point to it.
				FLayer& Line_ = Cord(Line, 26.f * Bulk, 0.26f, 0.f);
				Line_.Mode = 0.f; Line_.Flicker = 0.f; Line_.Pull = 0.6f; Line_.SizeEnd = 0.2f; Line_.Offset = -Ahead * 40.f; Line_.To = Ahead * (R * 1.6f) + FVector(0.f, 0.f, Lean_ * 0.4f); Line_.Glow *= 1.2f;
				FLayer& Tip = Spray(18, 3.2f, 90.f, 0.35f);
				Tip.Reach = 6.f; Tip.Along = 480.f; Tip.Mode = 1.f; Tip.Stretch = 1.6f; Tip.Offset = Ahead * R * 1.2f;
				if (!bSteel || (Hint & Swarms)) { FLayer& Drip = Cloud(Hint & Swarms ? TEXT("wisp") : Main, 5, 20.f, 58.f, 0.5f); Drip.Form = Line; Drip.To = Ahead * R * 1.3f; Drip.Reach = 4.f; }
				break;
			}
			case EBlow::Bash:
			{
				// A flat push of air straight ahead, as a shield or a fist gives.
				FLayer& Push = Wave(TEXT("shock"), 40.f, R * 1.35f, 0.32f, 0.f);
				Push.Way = (Look.Way.Quaternion() * FRotator(-90.f, 0.f, 0.f).Quaternion()).Rotator(); Push.Offset = Ahead * 45.f; Push.Up = 260.f;
				FLayer& Heart = Cloud(bSteel ? TEXT("gust") : Main, 5, 34.f, 105.f * Bulk, 0.4f);
				Heart.Reach = 14.f; Heart.Along = 260.f; Heart.Out = 40.f; Heart.Offset = Ahead * 30.f;
				FLayer& Bits = Spray(26, 3.8f, 60.f, 0.45f);
				Bits.Along = 420.f; Bits.Reach = 26.f; Bits.Up = 40.f; Bits.Offset = Ahead * 30.f;
				break;
			}
			case EBlow::Claws:
			{
				// One rake of a paw: three lines side by side, drawn together.
				const FRotator Tilt(0.f, 0.f, 38.f * Side);
				for (int32 Index = -1; Index <= 1; ++Index)
				{
					FLayer& Rake = Cord(Sweep, 17.f * Bulk, 0.34f, 0.f);
					Rake.Reach = R * (1.f - 0.04f * FMath::Abs(Index)); Rake.Folds = 1.7f; Rake.Mode = 2.f; Rake.Pull = 0.6f; Rake.SizeEnd = 0.6f; Rake.Turn = Side; Rake.Flicker = 0.f;
					Rake.Way = (Look.Way.Quaternion() * Tilt.Quaternion()).Rotator(); Rake.Offset = Rake.Way.RotateVector(FVector(0.f, 0.f, Index * 24.f));
				}
				Shed(R, 1.7f, Tilt, 20);
				break;
			}
			case EBlow::Front:
			{
				// A front of the stuff itself rolls away from the feet.
				const float Life = 0.6f;
				const FVector Low(0.f, 0.f, -55.f);
				if (bBolt)
				{
					for (int32 Index = -1; Index <= 1; ++Index)
					{
						FLayer& Leap = Cord(Line, 10.f - 3.f * FMath::Abs(Index), 0.3f, R * 0.14f);
						Leap.To = Ahead.RotateAngleAxis(Index * 24.f, FVector::UpVector) * R * 1.6f; Leap.Offset = Low * 0.5f; Leap.Along = 0.6f; Leap.Delay = 0.04f * FMath::Abs(Index);
					}
				}
				else
				{
					FLayer& Roll = Cloud(Look.Element == TEXT("Earth") ? TEXT("smoke") : Main, 20, 46.f, 118.f * Bulk, Life);
					Roll.Form = Sweep; Roll.Reach = R * 0.35f; Roll.Folds = 1.5f + 0.2f * (Nth % 3); Roll.Out = R * 2.4f; Roll.Drag = 1.1f; Roll.Curl *= 0.4f; Roll.Up = 30.f; Roll.Offset = Low;
				}
				FLayer& Bits = Spray(64, 4.6f, R * 2.7f, Life);
				Bits.Form = Sweep; Bits.Reach = R * 0.35f; Bits.Folds = 1.4f; Bits.Up = Look.Element == TEXT("Earth") ? 330.f : 130.f; Bits.Drag = 1.1f; Bits.Offset = Low;
				FLayer& Under = Wave(bBolt ? TEXT("bolt") : TEXT("shock"), R * 0.5f, R * 2.0f, Life, 0.f);
				Under.Offset = Ahead * R * 0.6f + FVector(0.f, 0.f, -82.f); Under.Glow *= 0.6f;
				break;
			}
			case EBlow::Lash:
			{
				FLayer& Whip = Cord(Line, 15.f * Bulk, 0.45f, 46.f);
				Whip.Mode = Matter.Cord == 2.f ? 3.f : Matter.Cord; Whip.Grain = 3.2f; Whip.Pull = 0.8f; Whip.To = Ahead * R * 1.7f + FVector(0.f, 0.f, -20.f); Whip.Along = 0.6f; Whip.Flicker = 0.f;
				FLayer& Crack = Spray(24, 3.6f, 240.f, 0.35f);
				Crack.Reach = 8.f; Crack.Offset = Ahead * R * 1.6f; Crack.Delay = 0.2f;
				break;
			}
			case EBlow::Touch:
			{
				// Something is drawn out of them and back along the arm.
				FLayer& Drawn = Cloud(TEXT("wisp"), 9, 40.f, 16.f, 0.7f);
				Drawn.Form = Ball; Drawn.Reach = 30.f; Drawn.Along = -R * 1.7f; Drawn.Offset = Ahead * R * 1.2f; Drawn.Drag = 0.4f; Drawn.Curl = 120.f; Drawn.Fall = 0.f;
				FLayer& Bits = Spray(34, 3.8f, 0.f, 0.75f);
				Bits.Form = Form; Bits.Reach = 42.f; Bits.Along = -R * 1.5f; Bits.Offset = Drawn.Offset; Bits.Drag = 0.5f; Bits.Fall = 0.f; Bits.Way = (Look.Way.Quaternion() * FRotator(-90.f, 0.f, 0.f).Quaternion()).Rotator(); Bits.Along = 0.f; Bits.Up = -R * 1.5f;
				break;
			}
			}
			break;
		}
		case EAshenSpell::Nova:
		{
			// One figure to each: what runs out from the caster is a cut, a quake, a cry, a pull, a burst or a flower.
			const float R = FMath::Max(Reach, 120.f);
			const float Life = FMath::Clamp(0.45f + R / 1400.f, 0.5f, 1.1f) / Quick;
			const FVector Low(0.f, 0.f, -60.f);
			const bool bCuts = bSteel && !(Hint & (Breaks | Falls | Calls)) && !Called.Contains(TEXT("Taunt"));
			const bool bCry = (Hint & Calls) || Called.Contains(TEXT("Taunt")) || Called.Contains(TEXT("Challenge")) || Called.Contains(TEXT("Oath"));
			if (bCuts)
			{
				// Once round for every time it hits.
				const bool bQuick = Called.Contains(TEXT("Flurry")) || Called.Contains(TEXT("Quick"));
				const FRotator Tilt(0.f, Look.Beat * 70.f, (bQuick ? 26.f : 7.f) * Side);
				const float Round = bQuick ? 2.4f : 6.1f;
				Edge(R * 0.82f, 50.f * Bulk, Round, Tilt, bQuick ? 0.3f : 0.46f);
				Shed(R * 0.82f, Round, Tilt, bQuick ? 24 : 54);
				if (Hint & Whirls) { FLayer& Air = Cloud(TEXT("gust"), 10, 50.f, 120.f, 0.6f); Air.Form = Ring; Air.Reach = R * 0.6f; Air.Swirl = 420.f * Side; Air.Glow *= 0.4f; Air.Offset = Low * 0.6f; }
			}
			else if (bCry)
			{
				// Sound: thin hoops one behind the other at the height of the chest, and the air shaking.
				for (int32 Beat = 0; Beat < 2 + Nth % 2; ++Beat)
				{
					FLayer& Hoop = Cord(Ring, 30.f - 6.f * Beat, Life * 0.9f, bBolt ? 22.f : 5.f);
					Hoop.Reach = R * (1.f - 0.08f * Beat); Hoop.Out = 0.08f; Hoop.Delay = Beat * 0.13f; Hoop.Mode = bBolt ? 0.f : 3.f; Hoop.Flicker = bBolt ? 22.f : 0.f; Hoop.Offset = FVector(0.f, 0.f, 20.f - 22.f * Beat); Hoop.Glow *= 0.85f;
				}
				FLayer& Breath = Wave(TEXT("gust"), R * 0.3f, R * 2.2f, Life, 0.f);
				Breath.Offset = Low; Breath.Glow *= 0.45f;
			}
			else if (Hint & Drinks)
			{
				FLayer& Whirl_ = Wave(TEXT("gust"), R * 2.2f, R * 0.35f, Life * 1.2f, 0.f);
				Whirl_.Offset = Low; Whirl_.Turn = 220.f * Way;
				FLayer& In = Cloud(Main, 22, R * 0.2f, R * 0.08f, Life * 1.1f);
				In.Form = Ring; In.Reach = R * 0.95f; In.Out = -R * 0.9f; In.Pull = 3.f; In.Swirl = 260.f * Way; In.Offset = Low * 0.5f;
				FLayer& Bits = Spray(130, 4.4f, -R, Life * 1.2f);
				Bits.Form = Form; Bits.Reach = R; Bits.Pull = 4.f; Bits.Swirl = 240.f * Way; Bits.Fall = 0.f; Bits.Offset = Low * 0.4f;
			}
			else if ((Hint & (Breaks | Falls)) || Look.Element == TEXT("Earth"))
			{
				// The ground heaves: stone leaps up in a ring and falls back through its own dust.
				FLayer& Ripple = Wave(TEXT("shock"), R * 0.3f, R * 2.3f, Life, 0.f);
				Ripple.Offset = Low;
				FLayer& Rock = Spray(120, 7.f, R * 1.3f, Life * 1.3f);
				Rock.Mode = Matter.Mote == 7.f || (Hint & Breaks) ? 7.f : Mote; Rock.Form = Form == Posts || Form == Petals ? Form : Ring; Rock.Reach = R * 0.4f; Rock.Up = 420.f + 60.f * (Nth % 3); Rock.Fall = 950.f; Rock.Offset = Low;
				Dust(Low, R * 0.75f, 14);
				if (bBolt) { Strands(5, R * 0.95f, 60.f, 8.f, 0.3f); }
			}
			else if (bBolt)
			{
				Strands(5 + Nth % 3, R, 60.f, 10.f, Life * 0.55f);
				FLayer& Flash_ = Cloud(TEXT("blast"), 2, R * 0.4f, R * 0.9f, 0.3f);
				Flash_.Reach = 4.f; Flash_.Offset = Low * 0.3f;
				FLayer& Bits = Spray(90, 3.6f, R * 2.4f, Life);
				Bits.Form = Ring; Bits.Reach = R * 0.3f; Bits.Up = 120.f; Bits.Offset = Low * 0.4f;
			}
			else if (Look.Element == TEXT("Ice"))
			{
				// Frost creeps out over the ground and stands up in splinters.
				Wave(TEXT("frost"), R * 0.4f, R * 2.2f, Life * 1.9f, 0.f).Offset = Low;
				FLayer& Spikes = Spray(110, 13.f, 26.f, Life * 1.7f);
				Spikes.Mode = 2.f; Spikes.Form = Form == Figure || Form == Petals ? Form : Ring; Spikes.Reach = R * 0.85f; Spikes.Up = 50.f; Spikes.Fall = 30.f; Spikes.Drag = 4.f; Spikes.SizeEnd = 9.f; Spikes.Height = 40.f; Spikes.Offset = Low;
				FLayer& Mist = Cloud(TEXT("wisp"), 12, R * 0.16f, R * 0.4f, Life * 1.5f);
				Mist.Form = Ring; Mist.Reach = R * 0.4f; Mist.Out = R * 0.8f; Mist.Drag = 2.4f; Mist.Offset = Low * 0.8f; Mist.Glow *= 0.6f;
			}
			else
			{
				// The stuff itself runs out in one ring, in the figure that is this skill's own.
				FLayer& Front = Cloud(Main, FMath::Clamp(FMath::RoundToInt(R / 13.f), 14, 40), R * 0.18f, R * 0.46f * Bulk, Life);
				Front.Form = Form == Disc || Form == Fan ? Ring : Form; Front.Reach = R * 0.3f; Front.Height = Form == Helix || Form == Cage ? 120.f : 16.f;
				Front.Out = R * 1.5f / Life * 0.62f; Front.Swirl = Whirl; Front.Offset = Low * 0.6f; Front.Drag = 1.8f; Front.Up = Hint & Haunts ? 120.f : 20.f;
				FLayer& Bits = Spray(FMath::Clamp(FMath::RoundToInt(R * 0.3f), 60, 200), 4.6f, R * 2.f, Life * 1.2f);
				Bits.Form = Front.Form; Bits.Reach = R * 0.4f; Bits.Height = 70.f; Bits.Up = 80.f + (Nth % 4) * 50.f; Bits.Swirl = Whirl * 1.3f; Bits.Offset = Low * 0.5f;
				FLayer& Ring_ = Wave(Nth % 2 ? TEXT("shock") : Main, R * 0.35f, R * 2.3f, Life, 0.f);
				Ring_.Offset = Low; Ring_.Glow *= 0.7f;
				if (Hint & (Binds | Stands)) { Strands(FMath::Clamp(int32(Folds), 3, 5), R * 0.8f, 150.f, Matter.Cord == 4.f ? 13.f : 12.f, Life * 1.2f); }
			}
			break;
		}
		case EAshenSpell::Strike:
		{
			// What comes down, comes down once; each element in its own way.
			const float R = Reach > 0.f ? Reach : 190.f;
			const FVector Low(0.f, 0.f, -70.f);
			const float Hit = 0.24f;
			if (bBolt)
			{
				for (int32 Index = 0; Index < 2; ++Index)
				{
					FLayer& Down = Cord(Line, Index ? 6.f : 19.f, Index ? 0.24f : 0.36f, Index ? 90.f : 52.f);
					Down.Offset = FVector(Between(-120.f, 120.f), Between(-120.f, 120.f), 760.f); Down.To = (Index ? FVector(Between(-90.f, 90.f), Between(-90.f, 90.f), 60.f) : Low) - Down.Offset; Down.Delay = Index * 0.05f;
				}
				Strands(3 + Nth % 3, R * 0.9f, 20.f, 6.f, 0.26f);
				FLayer& Bits = Spray(80, 3.8f, R * 2.6f, 0.5f);
				Bits.Form = Ring; Bits.Reach = 20.f; Bits.Up = 260.f; Bits.Offset = Low * 0.7f;
				Wave(TEXT("shock"), R * 0.3f, R * 2.2f, 0.4f, 0.f).Offset = Low;
			}
			else if (Look.Element == TEXT("Holy") || (Hint & Shines))
			{
				// A shaft of light opens over them, and what it touches rises.
				FLayer& Shaft = Cord(Line, 120.f * Bulk, 0.85f, 4.f);
				Shaft.Mode = 0.f; Shaft.Flicker = 0.f; Shaft.Offset = FVector(0.f, 0.f, 800.f); Shaft.To = Low - Shaft.Offset; Shaft.SizeEnd = 0.25f; Shaft.Pull = 1.1f; Shaft.Glow *= 0.7f;
				FLayer& Bits = Spray(90, 5.f, 60.f, 1.1f);
				Bits.Form = Form == Figure || Form == Petals ? Form : Ring; Bits.Reach = R * 0.55f; Bits.Up = 230.f; Bits.Fall = -40.f; Bits.Offset = Low; Bits.Delay = Hit * 0.6f; Bits.Swirl = Whirl * 0.5f;
				Wave(TEXT("shock"), R * 0.4f, R * 2.3f, 0.7f, Hit * 0.6f).Offset = Low;
			}
			else if (Look.Element == TEXT("Death") || Look.Element == TEXT("Shadow") || (Hint & Binds))
			{
				// It comes from below: fingers of the stuff close over them.
				Strands(5, R * 0.6f, 210.f, Matter.Cord == 4.f ? 12.f : 20.f, 0.8f);
				FLayer& Pit = Wave(TEXT("smoke"), R * 0.5f, R * 1.7f, 0.9f, 0.f);
				Pit.Offset = Low; Pit.Mode = 0.9f;
				FLayer& Up_ = Cloud(Main, 12, R * 0.2f, R * 0.4f, 0.8f);
				Up_.Form = Ring; Up_.Reach = R * 0.45f; Up_.Up = 260.f; Up_.Pull = 1.4f; Up_.Offset = Low;
			}
			else if (Look.Element == TEXT("Water") || Look.Element == TEXT("Nature") || Look.Element == TEXT("Wind"))
			{
				// A column bursts upward and falls back.
				FLayer& Column = Cloud(Main, 14, R * 0.24f, R * 0.5f * Bulk, 0.75f);
				Column.Form = Look.Element == TEXT("Wind") ? Helix : Disc; Column.Folds = 2.f; Column.Reach = R * 0.28f; Column.Height = Look.Element == TEXT("Wind") ? 240.f : 0.f; Column.Up = 560.f; Column.Fall = Look.Element == TEXT("Water") ? 700.f : 120.f; Column.Swirl = Look.Element == TEXT("Wind") ? 420.f * Way : 0.f; Column.Offset = Low;
				FLayer& Bits = Spray(120, 5.2f, R * 0.9f, 1.f);
				Bits.Form = Form == Petals ? Petals : Ring; Bits.Reach = R * 0.3f; Bits.Up = 520.f; Bits.Offset = Low; Bits.Swirl = Whirl;
				Wave(Look.Element == TEXT("Water") ? TEXT("splash") : TEXT("shock"), R * 0.5f, R * 2.2f, 0.6f, 0.1f).Offset = Low;
			}
			else if (bSteel || Look.Element == TEXT("Ice"))
			{
				// Blades or icicles straight down, that stand a moment where they struck.
				for (int32 Index = 0; Index < (bSteel ? 1 : 3); ++Index)
				{
					const FVector To_ = Index ? FVector(Between(-0.5f, 0.5f), Between(-0.5f, 0.5f), 0.f) * R : FVector::ZeroVector;
					FLayer& Down = Cord(Line, (bSteel ? 40.f : 26.f) * Bulk, 0.5f, 0.f);
					Down.Mode = bSteel ? 2.f : 0.f; Down.Flicker = 0.f; Down.Pull = 0.35f; Down.Along = 0.f; Down.Offset = To_ + FVector(40.f, 0.f, 620.f); Down.To = To_ + Low - Down.Offset; Down.Delay = Index * 0.07f;
				}
				FLayer& Bits = Spray(80, 6.f, R * 1.9f, 0.8f);
				Bits.Form = Ring; Bits.Reach = 24.f; Bits.Up = 240.f; Bits.Offset = Low * 0.8f; Bits.Delay = Hit;
				Wave(bSteel ? TEXT("shock") : TEXT("frost"), R * 0.4f, R * 2.f, bSteel ? 0.4f : 1.3f, Hit).Offset = Low;
			}
			else
			{
				// One burning or stony mass on a slant, and one great burst where it lands.
				const FVector Slant = FVector(Between(-0.35f, 0.35f), Between(-0.35f, 0.35f), 1.f).GetSafeNormal();
				FLayer& Mass = Cloud(Look.Element == TEXT("Earth") ? TEXT("smoke") : Main, 16, 74.f * Bulk, 40.f, 0.34f);
				Mass.Form = Line; Mass.Offset = Slant * 700.f; Mass.To = Low - Mass.Offset; Mass.Reach = 10.f; Mass.Curl = 20.f; Mass.Out = 0.f; Mass.Fall = 1800.f;
				FLayer& Path = Cord(Line, 62.f * Bulk, 0.42f, 6.f);
				Path.Mode = 3.f; Path.Offset = Mass.Offset; Path.To = Mass.To; Path.Pull = 0.7f;
				FLayer& Burst_ = Cloud(TEXT("blast"), 7, R * 0.4f, R * 1.1f * Bulk, 0.6f);
				Burst_.Reach = R * 0.15f; Burst_.Out = R * 0.9f; Burst_.Up = 110.f; Burst_.Delay = Hit; Burst_.Offset = Low * 0.4f;
				FLayer& Bits = Spray(130, 5.4f, R * 2.4f, 0.9f);
				Bits.Form = Form == Figure || Form == Petals ? Form : Ring; Bits.Reach = R * 0.2f; Bits.Up = 380.f + (Nth % 3) * 90.f; Bits.Fall = 650.f; Bits.Delay = Hit; Bits.Offset = Low * 0.6f;
				Wave(TEXT("shock"), R * 0.4f, R * 2.5f, 0.5f, Hit).Offset = Low;
				Dust(Low, R * 0.8f, 8).Delay = Hit;
			}
			break;
		}
		case EAshenSpell::Arc:
		{
			const float Far = To.Size();
			for (int32 Index = 0; Index < (bBolt ? 2 : 1); ++Index)
			{
				FLayer& Along = Cord(Line, bBolt ? 9.f - 2.f * Index : 20.f - 6.f * Index, bBolt ? 0.3f : 0.5f, bBolt ? FMath::Clamp(Far * 0.06f, 14.f, 50.f) : 16.f);
				Along.To = To;
				Along.Wander += Index * 3.1f;
				Along.Grain += Nth % 4;
			}
			FLayer& Bits = Spray(FMath::Clamp(FMath::RoundToInt(Far * 0.12f), 20, 120), 3.6f, 0.f, 0.55f);
			Bits.Form = Line; Bits.To = To; Bits.Reach = 12.f; Bits.Up = 24.f;
			if (!bBolt)
			{
				FLayer& Stream = Cloud(Main, FMath::Clamp(FMath::RoundToInt(Far / 42.f), 5, 22), 30.f, 62.f, 0.5f);
				Stream.Form = Line; Stream.To = To; Stream.Reach = 8.f;
			}
			break;
		}
		case EAshenSpell::Barrier:
		case EAshenSpell::Rise:
		{
			const float R = Reach > 0.f ? Reach : 70.f;
			const float Lasts = FMath::Max(Duration, 0.4f);
			const FVector Feet(0.f, 0.f, -85.f);
			// Ribbons of the stuff winding up, then a ring under the feet.
			const EForm Climb = Form == Disc || Form == Fan || Form == Ring ? Helix : Form;
			FLayer& Wind_ = Cloud(Main, 0, 34.f * Bulk, 66.f, 0.8f);
			Wind_.Rate = 15.f; Wind_.Flow = Lasts; Wind_.Form = Climb; Wind_.Reach = R; Wind_.Height = 60.f; Wind_.Folds = Climb == Helix ? 1.f + Nth % 3 : Folds; Wind_.Up = 170.f * Quick; Wind_.Swirl = (Whirl == 0.f ? 90.f : Whirl) * 0.7f; Wind_.Offset = Feet; Wind_.Fall = -30.f;
			FLayer& Bits = Spray(0, 4.4f, 12.f, 1.1f);
			Bits.Rate = 70.f; Bits.Flow = Lasts; Bits.Form = Form; Bits.Reach = R * 1.05f; Bits.Height = 30.f; Bits.Up = 150.f + (Nth % 4) * 30.f; Bits.Fall = -60.f; Bits.Swirl = Whirl; Bits.Offset = Feet;
			Wave(Nth % 2 ? TEXT("shock") : Main, R * 0.6f, R * 3.2f, 0.7f, 0.f).Offset = Feet + FVector(0.f, 0.f, 4.f);
			for (int32 Index = 0; Index < 1 + Nth % 2; ++Index)
			{
				FLayer& Coil = Cord(Helix, Matter.Cord == 4.f ? 7.f : 13.f, FMath::Min(Lasts + 0.4f, 1.5f), 4.f);
				Coil.Reach = R * (0.8f + 0.15f * Index); Coil.Height = 190.f; Coil.Folds = 1.2f + 0.4f * (Nth % 4); Coil.Wander = Index * 2.6f; Coil.Swirl = 2.4f * Way; Coil.Pull = 0.7f; Coil.Offset = Feet; Coil.Flicker = 0.f; Coil.Delay = Index * 0.12f;
			}
			break;
		}
		case EAshenSpell::Heal:
		{
			const float R = Reach > 0.f ? Reach : 90.f;
			const float Lasts = FMath::Max(Duration, 0.6f);
			const FVector Feet(0.f, 0.f, -80.f);
			FLayer& Soft = Cloud(TEXT("wisp"), 0, 44.f, 90.f, 1.1f);
			Soft.Rate = 14.f; Soft.Flow = Lasts; Soft.Form = Form; Soft.Reach = R * 0.7f; Soft.Up = 110.f; Soft.Swirl = 80.f * Way; Soft.Offset = Feet; Soft.Mode = 0.f; Soft.Fall = -20.f;
			FLayer& Bits = Spray(0, 5.4f, 8.f, 1.3f);
			Bits.Rate = 85.f; Bits.Flow = Lasts; Bits.Form = Form; Bits.Reach = R; Bits.Up = 120.f; Bits.Fall = -50.f; Bits.Swirl = 60.f * Way + Whirl * 0.3f; Bits.Offset = Feet; Bits.Curl *= 0.5f;
			Bits.Mode = Mote == 7.f ? 6.f : Mote;
			Wave(TEXT("shock"), R * 0.5f, R * 2.8f, 0.8f, 0.f).Offset = Feet;
			break;
		}
		case EAshenSpell::Pulse:
		{
			const float R = FMath::Max(Reach, 100.f);
			const FVector Low(0.f, 0.f, -58.f);
			FLayer& Ring_ = Wave(TEXT("shock"), R * 0.2f, R * 2.1f, 0.95f, 0.f);
			Ring_.Offset = Low; Ring_.Glow *= 0.8f;
			FLayer& Bits = Spray(42, 4.2f, R * 1.1f, 1.f);
			Bits.Form = Ring; Bits.Reach = 26.f; Bits.Up = 60.f; Bits.Offset = Low * 0.6f; Bits.Drag = 1.3f;
			break;
		}
		case EAshenSpell::BurningGround:
		case EAshenSpell::Field:
		{
			const float R = FMath::Max(Reach, 100.f);
			const float Lasts = FMath::Max(Duration, 1.f);
			const FVector Low(0.f, 0.f, 6.f);
			FLayer& Bed = Cloud(Main, 10, R * 0.30f, R * 0.44f * Bulk, 1.1f);
			Bed.Rate = FMath::Clamp(R / 16.f, 12.f, 34.f); Bed.Flow = Lasts; Bed.Form = Form == Fan ? Disc : Form; Bed.Reach = R * 0.9f; Bed.Height = 16.f; Bed.Up = Hint & Rains ? 0.f : 46.f; Bed.Swirl = Whirl; Bed.Offset = Low; Bed.FadeIn = 0.2f; Bed.Drag = 1.2f;
			if (Hint & Whirls) { Bed.Pull = 1.2f; Bed.Up = 120.f; }
			FLayer& Bits = Spray(30, 4.8f, 0.f, 1.2f);
			Bits.Rate = FMath::Clamp(R * 0.38f, 60.f, 210.f); Bits.Flow = Lasts; Bits.Form = Nth % 2 ? Disc : Form; Bits.Reach = R * 0.95f; Bits.Height = 40.f; Bits.Up = 70.f + (Nth % 4) * 45.f; Bits.Swirl = Whirl * 1.2f; Bits.Offset = Low;
			if (Hint & Rains || (Look.Element == TEXT("Ice") && Nth % 2))
			{
				Bits.Offset = FVector(0.f, 0.f, 620.f); Bits.Up = -950.f; Bits.Life = 0.7f; Bits.Spread = 0.1f; Bits.Drag = 0.1f; Bits.Stretch = 2.6f; Bits.Form = Disc; Bits.Rate *= 1.7f; Bits.Curl = 20.f;
				FLayer& Drops = Spray(0, 3.2f, 90.f, 0.35f);
				Drops.Rate = 120.f; Drops.Flow = Lasts; Drops.Form = Disc; Drops.Reach = R * 0.95f; Drops.Up = 150.f; Drops.Fall = 700.f; Drops.Offset = Low; Drops.Delay = 0.6f;
			}
			// Its mark on the floor, turning slowly for as long as it lasts.
			FLayer& Mark = Wave(Hint & Written ? TEXT("bolt") : Hint & Whirls ? TEXT("gust") : Nth % 2 ? Other : Main, R * 1.9f, R * 2.1f, 1.4f, 0.f);
			Mark.Rate = 1.6f; Mark.Flow = Lasts; Mark.Offset = Low; Mark.FadeIn = 0.3f; Mark.Turn = (Hint & Whirls ? 160.f : 30.f) * Way; Mark.Glow *= 0.45f;
			if (Hint & (Binds | Stands | Written) || Matter.Cord == 4.f)
			{
				Strands(FMath::Clamp(int32(Folds), 3, 7), R * 0.8f, Hint & Stands ? 240.f : 90.f, Matter.Cord == 4.f ? 12.f : 9.f, FMath::Min(Lasts, 3.5f));
			}
			else if (bBolt || Nth % 3 == 1)
			{
				for (int32 Again = 0; Again < FMath::Clamp(FMath::RoundToInt(Lasts / 0.7f), 1, 9); ++Again)
				{
					FLayer& Leap = Cord(Line, bBolt ? 7.f : 14.f, bBolt ? 0.3f : 0.7f, R * 0.14f);
					const float Angle = Again * 2.4f + Nth;
					Leap.Offset = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.05f) * R * 0.85f;
					Leap.To = FVector(FMath::Cos(Angle + 2.2f), FMath::Sin(Angle + 2.2f), 0.3f) * R * 0.8f - Leap.Offset;
					Leap.Delay = 0.3f + Again * 0.7f;
				}
			}
			break;
		}
		}
		return Out;
	}
}
