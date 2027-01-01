#include "AshenTrade.h"

#include "AshenStyle.h"
#include "AshenTradeLook.h"
#include "AshenVoice.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SToolTip.h"
#include "Widgets/Text/STextBlock.h"

// The window of a shop as Ashen Descent draws it: the talk with the keeper, the ledger with its counter, and the blueprint table.

namespace
{
	const FLinearColor Clear(0.f, 0.f, 0.f, 0.f);

	const TCHAR* TownNames[] = { TEXT("Ashen Hollow"), TEXT("Rimehold"), TEXT("Cinderreach"), TEXT("Mirefen"), TEXT("Tidewreck"), TEXT("Starfall Sanctum") };

	struct FWords_
	{
		TArray<const TCHAR*> Greets, Buys, Sells, Forges, Greats, Breaks;
	};

	const FWords_& WordsOf(FName Shop)
	{
		static const TMap<FName, FWords_> All = {
			{ TEXT("smi"), { { TEXT("\"Mind the sparks. What are we making today?\""), TEXT("\"Another hero, another pile of broken steel. Good. Bring it here.\""), TEXT("\"The forge is hot and so is my temper. Speak.\"") },
				{ TEXT("\"Good stock. Use it well.\""), TEXT("\"That will forge nicely.\"") }, { TEXT("\"Sold.\"") }, { TEXT("\"Not bad at all.\""), TEXT("\"Solid work. Mine, but still.\""), TEXT("\"There. Feel the balance.\"") },
				{ TEXT("\"Now THAT is a piece worth its name!\""), TEXT("\"Ha! The forge liked that one.\"") }, { TEXT("\"Into the crucible it goes.\""), TEXT("\"Plenty to work with here.\"") } } },
			{ TEXT("arm"), { { TEXT("\"Welcome to the rack. Everything you see is for sale, and everything fits someone.\""), TEXT("\"Looking for something to wear, or something to survive in?\""), TEXT("\"Steel does not care who wears it. Wear it well.\"") },
				{ TEXT("\"An excellent choice.\""), TEXT("\"That suits you. Truly.\""), TEXT("\"Wear it in good health.\"") }, { TEXT("\"I will find it a new owner.\"") } } },
			{ TEXT("sup"), { { TEXT("\"Ah, a customer! Something for the wounds, or something for the road?\""), TEXT("\"Mind the cauldron, dear. What do you need?\""), TEXT("\"Potions, tonics, a scroll or two. All fresh.\"") },
				{ TEXT("\"Drink it when you need it, not before.\""), TEXT("\"That should keep you breathing.\""), TEXT("\"Shake well, dear.\"") } } },
			{ TEXT("tra"), { { TEXT("\"Loot is only worth what someone will pay. I pay.\""), TEXT("\"What have you dragged up from the dark this time?\""), TEXT("\"Scales are balanced, coin is ready. Show me.\"") },
				{ TEXT("\"More room for more loot.\"") }, { TEXT("\"Pleasure doing business.\""), TEXT("\"Coin for loot. The oldest trade.\"") }, {}, {}, { TEXT("\"Bits and pieces. The smith will love these.\""), TEXT("\"Broken down nicely.\"") } } },
			{ TEXT("gam"), { { TEXT("\"Sit. The cards have been waiting for you.\""), TEXT("\"I saw you coming, of course.\""), TEXT("\"Coin on the table, and your fate in my hands.\"") },
				{ TEXT("\"The cards have spoken.\""), TEXT("\"Interesting... very interesting.\""), TEXT("\"Fate is fickle. Draw again?\"") } } },
			{ TEXT("gld"), { { TEXT("\"Welcome to the guild hall. The notices are on the board.\""), TEXT("\"Back in one piece! Need work?\""), TEXT("\"Sign the ledger, take a notice, come back alive.\"") }, { TEXT("\"Good luck out there.\"") } } },
			{ TEXT("tav"), { { TEXT("\"Sit, eat. The stairs will still be there in the morning.\"") }, { TEXT("\"Eat it while it's hot.\""), TEXT("\"That will put the colour back in you.\"") } } },
			{ TEXT("arc"), { { TEXT("\"Steady, now. A crystal set crooked sings out of tune.\"") }, { TEXT("\"Listen to it hum. Good.\"") } } },
			{ TEXT("kennel"), { { TEXT("\"Feed them well and they will follow you into the fire.\"") }, { TEXT("\"Look at that tail go.\"") } } },
			{ TEXT("charnel"), { { TEXT("\"Every seam holds. I stitched them myself.\"") }, { TEXT("\"Hold still. Not you. It.\"") } } } };
		static const FWords_ None = { { TEXT("\"Hello.\"") } };
		const FWords_* Found = All.Find(Shop);
		return Found ? *Found : None;
	}

	/** What the hero says to be shown each trade. */
	const TCHAR* AskFor(const FString& Tab)
	{
		static const TMap<FString, const TCHAR*> Asks = { { TEXT("Workbench"), TEXT("Let me use your workbench") }, { TEXT("Enhance"), TEXT("Enhance my gear") }, { TEXT("Repair"), TEXT("Mend what I carry") }, { TEXT("Gathering tools"), TEXT("I need better tools") }, { TEXT("Dragonforge"), TEXT("Show me the Dragonforge") },
			{ TEXT("Smelting"), TEXT("I have ore to smelt") }, { TEXT("Recipe Book"), TEXT("Let me see the recipe book") }, { TEXT("Salvage"), TEXT("I have gear to salvage") }, { TEXT("Materials"), TEXT("What materials do I have?") }, { TEXT("Arms and armour"), TEXT("Show me your wares") }, { TEXT("Sell"), TEXT("I have loot to sell") },
			{ TEXT("Potions and tonics"), TEXT("Show me your remedies") }, { TEXT("The cauldron"), TEXT("May I use the cauldron?") }, { TEXT("Rekindling"), TEXT("That ember in its cage...") }, { TEXT("Training"), TEXT("Would you train a beast for me?") }, { TEXT("Strongboxes"), TEXT("Read my fate: the strongboxes") }, { TEXT("Bone dice"), TEXT("Roll the bones with me") }, { TEXT("Fortune"), TEXT("Tell me what waits below") }, { TEXT("Quest Board"), TEXT("Show me the Quest Board") },
			{ TEXT("Your quests"), TEXT("My quests") }, { TEXT("Rank"), TEXT("What's my guild standing?") }, { TEXT("Guild Store"), TEXT("Open the Guild Store") }, { TEXT("Guild Shop"), TEXT("Show me the guild armory") }, { TEXT("Bounties"), TEXT("Bestiary bounties") }, { TEXT("The table"), TEXT("Something hot, please") }, { TEXT("Cooking"), TEXT("Let me use the fire") }, { TEXT("Crystals"), TEXT("I want to grow a crystal") },
			{ TEXT("Enchanting"), TEXT("Enchant my weapon") }, { TEXT("Scabbards"), TEXT("Make me a scabbard") }, { TEXT("Companions"), TEXT("Show me the companions") }, { TEXT("Food"), TEXT("Something for a hungry beast") }, { TEXT("Barding and collars"), TEXT("Barding and collars") }, { TEXT("Grafts"), TEXT("Show me what you sew") },
			{ TEXT("Pouches and scrolls"), TEXT("Upgrade my bags") } };
		const TCHAR* const* Found = Asks.Find(Tab);
		return Found ? *Found : nullptr;
	}

	/** Which chalk drawing goes with a pattern, how much of the sheet it fills, and places along it to point at. */
	struct FChalk { FVector4f Box = FVector4f(.1f, .1f, .9f, .9f); TArray<FVector2f> Along; };
	const FChalk& ChalkOf(const FString& Name)
	{
		static TMap<FString, FChalk> All;
		if (All.IsEmpty())
		{
			FString Text;
			TSharedPtr<FJsonObject> Root;
			if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Blueprints.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid())
			{
				for (const auto& Each : Root->Values)
				{
					const TSharedPtr<FJsonObject> One = Each.Value->AsObject();
					FChalk& Chalk = All.Add(FString(Each.Key));
					const TArray<TSharedPtr<FJsonValue>>& B = One->GetArrayField(TEXT("b"));
					Chalk.Box = FVector4f(B[0]->AsNumber(), B[1]->AsNumber(), B[2]->AsNumber(), B[3]->AsNumber());
					for (const TSharedPtr<FJsonValue>& P : One->GetArrayField(TEXT("p")))
					{
						Chalk.Along.Add(FVector2f(P->AsArray()[0]->AsNumber(), P->AsArray()[1]->AsNumber()));
					}
				}
			}
			All.FindOrAdd(TEXT(""));
		}
		const FChalk* Found = All.Find(Name);
		return Found ? *Found : All[TEXT("")];
	}

	/** The sheet of drafting paper: the piece in chalk, its side elevation, and a line to each part with what it is made of. */
	class SBlueprint : public SLeafWidget
	{
	public:
		struct FNote { FString Part, Stuff; bool bChosen = false; };
		SLATE_BEGIN_ARGS(SBlueprint) {}
			SLATE_ARGUMENT(const FSlateBrush*, Front)
			SLATE_ARGUMENT(const FSlateBrush*, Side)
			SLATE_ARGUMENT(const FSlateBrush*, Paper)
			SLATE_ARGUMENT(FChalk, Chalk)
			SLATE_ARGUMENT(TArray<FNote>, Notes)
			SLATE_ARGUMENT(FString, Slot)
			SLATE_ARGUMENT(FString, Pattern)
			SLATE_ARGUMENT(FString, Smith)
			SLATE_ARGUMENT(int32, Level)
			SLATE_ARGUMENT(int32, Sheet)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			Front = Args._Front; Side = Args._Side; Paper = Args._Paper; Chalk = Args._Chalk; Notes = Args._Notes;
			Slot = Args._Slot; Pattern = Args._Pattern; Smith = Args._Smith; Level = Args._Level; Sheet = Args._Sheet;
		}
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(660.0, 440.0); }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const FVector2f Size(Geometry.GetLocalSize());
			auto At = [&Geometry](float X, float Y, float W, float H) { return Geometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))); };
			auto Line_ = [&](TArray<FVector2f> Points, const FLinearColor& Colour, float Thick = 1.f) { FSlateDrawElement::MakeLines(Out, Layer + 2, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Colour, true, Thick); };
			auto Write = [&](const FString& Text, float X, float Y, int32 Size_, const FLinearColor& Colour, bool bBold = true) { FSlateDrawElement::MakeText(Out, Layer + 3, At(X, Y, 400.f, 30.f), Text, AshenStyle::Font(bBold, Size_), ESlateDrawEffect::None, Colour); };
			const FLinearColor Ink = Hex(TEXT("CFE6FF")), Bright = Hex(TEXT("FFE9A0"));
			FSlateDrawElement::MakeBox(Out, Layer, At(0.f, 0.f, Size.X, Size.Y), Paper, ESlateDrawEffect::None, Paper->GetTint(Style));
			for (float X = 20.f; X < Size.X - 4.f; X += 20.f) { Line_({ FVector2f(X, 4.f), FVector2f(X, Size.Y - 4.f) }, Ink.CopyWithNewOpacity(FMath::Fmod(X, 100.f) < 1.f ? 0.10f : 0.045f)); }
			for (float Y = 20.f; Y < Size.Y - 4.f; Y += 20.f) { Line_({ FVector2f(4.f, Y), FVector2f(Size.X - 4.f, Y) }, Ink.CopyWithNewOpacity(FMath::Fmod(Y, 100.f) < 1.f ? 0.10f : 0.045f)); }
			const float Foot = Size.Y - 52.f, Top = 34.f;
			Write(TEXT("B L U E P R I N T"), 16.f, 9.f, 13, FLinearColor::White);
			{
				const FString Which = Slot.ToUpper() + TEXT("  ·  ") + Pattern.ToUpper();
				Write(Which, Size.X - 24.f - Which.Len() * 7.6f, 10.f, 11, Ink);
			}
			Line_({ FVector2f(12.f, Top), FVector2f(Size.X - 12.f, Top) }, Ink.CopyWithNewOpacity(.45f));
			// The piece itself, and the same turned a quarter.
			const float High = Foot - Top - 40.f, Wide = FMath::Min(High, Size.X * .56f), PX = Size.X * .36f - Wide / 2.f + 22.f, PY = Top + 8.f + (High - Wide) / 2.f;
			if (Front) { FSlateDrawElement::MakeBox(Out, Layer + 1, At(PX, PY, Wide, Wide), Front, ESlateDrawEffect::None, Hex(TEXT("E8F4FF"))); }
			if (Side)
			{
				const float S = 100.f;
				FSlateDrawElement::MakeBox(Out, Layer + 1, At(16.f, Top + 10.f, S, S), Side, ESlateDrawEffect::None, Hex(TEXT("C8E2FF"), .85f));
				Line_({ FVector2f(16.f, Top + 10.f), FVector2f(16.f + S, Top + 10.f), FVector2f(16.f + S, Top + 10.f + S), FVector2f(16.f, Top + 10.f + S), FVector2f(16.f, Top + 10.f) }, Ink.CopyWithNewOpacity(.35f));
				Write(TEXT("SIDE ELEVATION"), 18.f, Top + 13.f + S, 8, Ink.CopyWithNewOpacity(.75f), false);
			}
			const float X0 = PX + Chalk.Box.X * Wide, Y0 = PY + Chalk.Box.Y * Wide, X1 = PX + Chalk.Box.Z * Wide, Y1 = PY + Chalk.Box.W * Wide;
			auto Arrow = [&](const FVector2f& A, const FVector2f& B)
			{
				const FLinearColor Faint = Ink.CopyWithNewOpacity(.65f);
				const FVector2f Way = (B - A).GetSafeNormal() * 7.f, Off(-Way.Y * .45f, Way.X * .45f);
				Line_({ A, B }, Faint);
				Line_({ A + Way + Off, A, A + Way - Off }, Faint);
				Line_({ B - Way + Off, B, B - Way - Off }, Faint);
			};
			Arrow(FVector2f(X0, Y1 + 12.f), FVector2f(X1, Y1 + 12.f));
			Write(FString::Printf(TEXT("ITEM LEVEL %d"), Level), (X0 + X1) / 2.f - 38.f, Y1 + 15.f, 9, Ink.CopyWithNewOpacity(.85f), false);
			Arrow(FVector2f(X0 - 13.f, Y0), FVector2f(X0 - 13.f, Y1));
			// A line to every part.
			const float LX = Size.X * .735f;
			for (int32 Index = 0; Index < Notes.Num(); ++Index)
			{
				const FNote& Each = Notes[Index];
				const float LY = Top + 38.f + Index * (Foot - Top - 70.f) / FMath::Max(1, Notes.Num() - 1);
				const int32 Which = Chalk.Along.Num() ? FMath::Clamp(FMath::FloorToInt((Index + .5f) / Notes.Num() * Chalk.Along.Num()), 0, Chalk.Along.Num() - 1) : 0;
				const FVector2f Spot = Chalk.Along.Num() ? FVector2f(PX, PY) + Chalk.Along[Which] * Wide : FVector2f(PX + Wide / 2.f, PY + Wide / 2.f);
				const FLinearColor Tone = Each.bChosen ? Bright : Ink;
				Line_({ Spot, FVector2f(LX - 10.f, LY), FVector2f(LX - 3.f, LY) }, Tone.CopyWithNewOpacity(Each.bChosen ? .85f : .4f), 1.2f);
				FSlateDrawElement::MakeBox(Out, Layer + 3, At(Spot.X - 3.f, Spot.Y - 3.f, 6.f, 6.f), &Dot, ESlateDrawEffect::None, Tone);
				Write(Each.Part.ToUpper(), LX, LY - 17.f, 10, Ink);
				Write(Each.Stuff, LX, LY - 2.f, 11, Tone);
			}
			// The title block.
			Line_({ FVector2f(12.f, Foot), FVector2f(Size.X - 12.f, Foot), FVector2f(Size.X - 12.f, Size.Y - 10.f), FVector2f(12.f, Size.Y - 10.f), FVector2f(12.f, Foot) }, Ink.CopyWithNewOpacity(.5f));
			const TPair<const TCHAR*, FString> Cells[] = { { TEXT("PATTERN"), Pattern }, { TEXT("SMITH"), Smith }, { TEXT("ITEM LEVEL"), FString::FromInt(Level) }, { TEXT("SHEET"), FString::Printf(TEXT("%03d"), Sheet) } };
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const float X = 12.f + Index * (Size.X - 24.f) / 4.f;
				if (Index) { Line_({ FVector2f(X, Foot), FVector2f(X, Size.Y - 10.f) }, Ink.CopyWithNewOpacity(.4f)); }
				Write(Cells[Index].Key, X + 9.f, Foot + 4.f, 8, Ink.CopyWithNewOpacity(.8f), false);
				Write(Cells[Index].Value, X + 9.f, Foot + 17.f, 12, FLinearColor::White);
			}
			return Layer + 4;
		}

	private:
		const FSlateBrush* Front = nullptr;
		const FSlateBrush* Side = nullptr;
		const FSlateBrush* Paper = nullptr;
		FSlateRoundedBoxBrush Dot = FSlateRoundedBoxBrush(FLinearColor::White, 3.f);
		FChalk Chalk;
		TArray<FNote> Notes;
		FString Slot, Pattern, Smith;
		int32 Level = 1, Sheet = 1;
	};
}

FString SAshenTrade::Role(FName Shop)
{
	static const TMap<FName, const TCHAR*> Roles = { { TEXT("smi"), TEXT("Blacksmith") }, { TEXT("arm"), TEXT("Armorer") }, { TEXT("gam"), TEXT("Fortune Teller") }, { TEXT("sup"), TEXT("Apothecary") }, { TEXT("tra"), TEXT("Trader") }, { TEXT("gld"), TEXT("Guild Attendee") },
		{ TEXT("kennel"), TEXT("Beast Keeper") }, { TEXT("charnel"), TEXT("Bonewright") }, { TEXT("tav"), TEXT("Innkeeper") }, { TEXT("arc"), TEXT("Arcanist") } };
	const TCHAR* const* Found = Roles.Find(Shop);
	return Found ? *Found : TEXT("");
}

FString SAshenTrade::SignFor(const FString& Tab)
{
	static const TMap<FString, const TCHAR*> Signs = { { TEXT("Workbench"), TEXT("forge") }, { TEXT("Enhance"), TEXT("upg") }, { TEXT("Repair"), TEXT("repair") }, { TEXT("Gathering tools"), TEXT("tools") }, { TEXT("Dragonforge"), TEXT("drg") }, { TEXT("Smelting"), TEXT("smelt") }, { TEXT("Recipe Book"), TEXT("rbook") }, { TEXT("Salvage"), TEXT("salv") }, { TEXT("Materials"), TEXT("mats") },
		{ TEXT("Arms and armour"), TEXT("arm") }, { TEXT("Sell"), TEXT("sell") }, { TEXT("Potions and tonics"), TEXT("sup") }, { TEXT("The cauldron"), TEXT("alch") }, { TEXT("Rekindling"), TEXT("alch") }, { TEXT("Training"), TEXT("kennel") }, { TEXT("Strongboxes"), TEXT("gam") }, { TEXT("Bone dice"), TEXT("bones") }, { TEXT("Fortune"), TEXT("gam") }, { TEXT("Quest Board"), TEXT("qst") }, { TEXT("Your quests"), TEXT("qac") }, { TEXT("Rank"), TEXT("gld") }, { TEXT("Guild Store"), TEXT("gsh") }, { TEXT("Guild Shop"), TEXT("gsp") }, { TEXT("Bounties"), TEXT("bnt") },
		{ TEXT("The table"), TEXT("tav") }, { TEXT("Cooking"), TEXT("cook") }, { TEXT("Crystals"), TEXT("crys") }, { TEXT("Enchanting"), TEXT("ench") }, { TEXT("Scabbards"), TEXT("shth") }, { TEXT("Companions"), TEXT("kennel") }, { TEXT("Food"), TEXT("kennel") }, { TEXT("Barding and collars"), TEXT("kennel") }, { TEXT("Grafts"), TEXT("charnel") }, { TEXT("Pouches and scrolls"), TEXT("up") },
		{ TEXT("Sawmill"), TEXT("saw") }, { TEXT("Herb bench"), TEXT("herb") }, { TEXT("Fishmonger"), TEXT("fish") }, { TEXT("Professions"), TEXT("tools") } };
	const TCHAR* const* Found = Signs.Find(Tab);
	return FString(TEXT("Shop/Sign_")) + (Found ? *Found : TEXT("sup"));
}

FString SAshenTrade::IconOf(FName Key)
{
	return TEXT("Stuff/") + Key.ToString();
}

// ---- talking to the keeper

void SAshenTrade::Tell(const FString& Said)
{
	Spoken = Said;
	SpokenAt = FPlatformTime::Seconds();
	Talk();
}

void SAshenTrade::Go(int32 InTab)
{
	bTalking = false;
	bBench = Tabs.Num() > 1;
	Tab = InTab;
	Laid.Reset();
	Picked = INDEX_NONE;
	Selected.Reset();
	Search.Reset();
	Kind = TEXT("All");
	Notice.Reset();
	Rolling.Reset();
	RolledTo = 0.f;
	AshenVoice::Play(Game.Get(), TEXT("ui"));
	Rebuild();
}

void SAshenTrade::Choose(int32 Option)
{
	if (Options.IsValidIndex(Option))
	{
		const TFunction<void()> Do_ = Options[Option].Value;
		AshenVoice::Play(Game.Get(), TEXT("ui"));
		Do_();
	}
}

void SAshenTrade::Talk()
{
	bTalking = true;
	const FWords_& Mine = WordsOf(Shop);
	if (Spoken.IsEmpty())
	{
		Spoken = Mine.Greets[FMath::RandHelper(Mine.Greets.Num())];
		SpokenAt = FPlatformTime::Seconds();
	}
	Options.Reset();
	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		const TCHAR* Ask = AskFor(Tabs[Index].Key);
		Options.Emplace(Ask ? FString(Ask) : Tabs[Index].Key, [this, Index] { Go(Index); });
	}
	if (Shop == TEXT("smi"))
	{
		Options.Emplace(TEXT("How does crafting work?"), [this] { Tell(TEXT("\"Every part matters. The blade sets the bite, the guard and hilt add their own nature, and a good gem in the pommel does the rest. Change the iron for silver and the dead will fear it. Swap leather for silk on the grip and spells come quicker. Try things. Write down what works.\"")); });
	}
	else if (Shop == TEXT("sup"))
	{
		Options.Emplace(TEXT("What's today's special?"), [this] { Tell(FString::Printf(TEXT("\"Today: %s, a quarter off. Fresh this morning.\""), *AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Game->Special()).DisplayName)); });
	}
	else if (Shop == TEXT("tra"))
	{
		Options.Emplace(TEXT("What do you do with it all?"), [this] { Tell(TEXT("\"Sell it to me for coin, or break it down for the smith's materials right here. I keep a salvaging bench in the back. Lock anything you love so I don't take it by mistake.\"")); });
	}
	else if (Shop == TEXT("gam"))
	{
		Options.Emplace(TEXT("Who are you?"), [this] { Tell(FString::Printf(TEXT("\"Cross my palm with Cinders, and I tell you which tunnel bites. I am %s. Not all monsters bite. Most of us just charge.\""), *Keeper)); });
	}
	else if (Shop == TEXT("gld"))
	{
		Options.Emplace(TEXT("I've finished some work"), [this]
		{
			int32 Done = 0;
			for (int32 Index = Game->Hero().Quests.Num() - 1; Index >= 0; --Index)
			{
				if (Game->QuestDone(Game->Hero().Quests[Index]))
				{
					Game->HandIn(Index);
					++Done;
				}
			}
			Tell(Done ? FString::Printf(TEXT("\"%d job%s done! Here is your pay, and the guild's thanks.\""), Done, Done > 1 ? TEXT("s") : TEXT(""))
				: Game->Hero().Quests.Num() ? FString(TEXT("\"Nothing finished yet. Come back when the work is done.\"")) : FString(TEXT("\"You have no quests. Try the Quest Board.\"")));
		});
	}
	const int32 Here = FMath::Clamp(Game->TownIndex(), 0, 5);
	Options.Emplace(FString(TEXT("Tell me about ")) + TownNames[Here], [this, Here]
	{
		static const TCHAR* Tales[] = { TEXT("\"Ashen Hollow was built by the first delvers. Every wall is older than the oldest of us.\""), TEXT("\"Rimehold sits under a glacier. The ice keeps the dead quiet, mostly.\""), TEXT("\"Cinderreach was built over magma rivers. Rent is cheap. Boots are not.\""),
			TEXT("\"Mirefen stands on stilts above the glowing bog. Don't eat the mushrooms.\""), TEXT("\"Tidewreck was a port, once. Then the sea came down here with it.\""), TEXT("\"Starfall Sanctum was built where the stars fell. Some say they are still falling.\"") };
		Tell(Tales[Here]);
	});
	Options.Emplace(TEXT("Farewell"), [this] { OnClose.ExecuteIfBound(); });

	TSharedRef<SWrapBox> Asks = SNew(SWrapBox).PreferredSize(900.f).InnerSlotPadding(FVector2D(7.0, 7.0));
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		Asks->AddSlot()
		[
			Press(SNew(SBox).WidthOverride(292.f).HeightOverride(38.f)
				[
					Plate(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
						[
							SNew(SBox).WidthOverride(22.f).HeightOverride(20.f)[Plate(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Index < 9 ? FString::FromInt(Index + 1) : FString(TEXT("·")), 9, Hex(TEXT("FFF4E0")), true)], Hex(TEXT("C8641E")), Gilt, 5.f, FMargin(0.f), 1.f)]
						]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Options[Index].Key, 11, Plain)],
						Hex(TEXT("21160E")), Line, 6.f, FMargin(9.f, 4.f), 1.f)
				], [this, Index] { Choose(Index); })
		];
	}
	Root->SetContent(SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Top)[SNew(SBox).HeightOverride(56.f)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor::Black)]]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(56.f)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(FLinearColor::Black)]]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 66.f)
		[
			SNew(SBox).WidthOverride(956.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().Padding(0.f, 17.f, 0.f, 0.f)
				[
					Plate(Plate(SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							// The words come as they are spoken.
							SNew(SBox).MinDesiredHeight(74.f)
							[
								SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Italic", 15)).ColorAndOpacity(Hex(TEXT("F4E8D0"))).WrapTextAt(890.f)
								.Text_Lambda([this] { return FText::FromString(Spoken.Left(FMath::Min(Spoken.Len(), FMath::FloorToInt((FPlatformTime::Seconds() - SpokenAt) * 60.0)))); })
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Asks],
						Hex(TEXT("1C130D"), .97f), Hex(TEXT("6A4E26")), 8.f, FMargin(16.f, 22.f, 16.f, 12.f), 1.f), Hex(TEXT("24170E"), .98f), Gilt, 12.f, FMargin(5.f), 1.5f)
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20.f, 0.f, 0.f, 0.f)
				[
					Plate(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Keeper, 16, Hex(TEXT("FFE9A0")), true)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 2.f, 0.f, 0.f)[Words(Role(Shop) + TEXT("  ·  ") + Title, 10, Hex(TEXT("D8C8A0")))],
						Hex(TEXT("4A2E14")), Gilt, 8.f, FMargin(15.f, 5.f), 2.f)
				]
			]
		]);
}

void SAshenTrade::React(const TCHAR* What)
{
	const FWords_& Mine = WordsOf(Shop);
	const FString Kind_(What);
	const TArray<const TCHAR*>& Of = Kind_ == TEXT("sell") ? Mine.Sells : Kind_ == TEXT("forge") ? Mine.Forges : Kind_ == TEXT("great") ? Mine.Greats : Kind_ == TEXT("break") ? Mine.Breaks : Mine.Buys;
	if (Of.Num() && !Keeper.IsEmpty())
	{
		Quote = Of[FMath::RandHelper(Of.Num())];
	}
}

// ---- small parts

TSharedRef<SWidget> SAshenTrade::Coin(const FString& Text, int32 Size, const FLinearColor& Colour)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)[Picture(TEXT("Shop/Frame_Coin"), Size + 2.f)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Text, Size, Colour, true)];
}

TSharedRef<SWidget> SAshenTrade::Pill(const FString& Text, const FLinearColor& Colour)
{
	return Plate(Words(Text, 9, Colour), FLinearColor(0.f, 0.f, 0.f, .35f), Colour * .55f, 9.f, FMargin(8.f, 2.f), 1.f);
}

TSharedRef<SWidget> SAshenTrade::Frame(TSharedRef<SWidget> Inside, const FLinearColor& Glow)
{
	TSharedRef<SOverlay> All = SNew(SOverlay)
		+ SOverlay::Slot()[Plate(SNew(SSpacer), Hex(TEXT("100B08")), Hex(TEXT("000000")), 12.f, FMargin(0.f), 1.f)]
		+ SOverlay::Slot().VAlign(VAlign_Top).Padding(2.f)[SNew(SBox).HeightOverride(460.f)[SNew(SImage).Image(Box(Clear, Clear, 12.f, 0.f))]]
		+ SOverlay::Slot().VAlign(VAlign_Top).Padding(6.f)
		[
			SNew(SBox).HeightOverride(300.f).Clipping(EWidgetClipping::ClipToBounds)
			[
				// The light of the trade, from above.
				SNew(SBox).Padding(FMargin(-120.f, -300.f, -120.f, 0.f))[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Glow"))).ColorAndOpacity(Glow.CopyWithNewOpacity(.26f))]
			]
		]
		+ SOverlay::Slot().Padding(5.f)[SNew(SImage).Image(Box(Clear, Hex(TEXT("6A4E26")), 9.f, 1.f))]
		+ SOverlay::Slot().Padding(8.f)[SNew(SImage).Image(Box(Clear, Gilt.CopyWithNewOpacity(.35f), 7.f, 1.f))]
		+ SOverlay::Slot().Padding(FMargin(24.f, 18.f, 24.f, 18.f))[Inside];
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const bool bRight = Corner & 1, bLow = Corner & 2;
		All->AddSlot().HAlign(bRight ? HAlign_Right : HAlign_Left).VAlign(bLow ? VAlign_Bottom : VAlign_Top).Padding(3.f)
		[
			SNew(SBox).WidthOverride(56.f).HeightOverride(56.f).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SImage).Image(Seen(TEXT("Shop/Frame_Corner"))).RenderTransformPivot(FVector2D(.5, .5)).RenderTransform(FSlateRenderTransform(FScale2D(bRight ? -1.f : 1.f, bLow ? -1.f : 1.f)))
			]
		];
	}
	All->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, -3.f, 0.f, 0.f)[SNew(SBox).WidthOverride(120.f).HeightOverride(22.f).Visibility(EVisibility::HitTestInvisible)[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Crest")))]];
	return All;
}

TSharedRef<SWidget> SAshenTrade::Header(const FLinearColor& Glow, bool bShort)
{
	const FString Sign = Has(TEXT("Shop/Sign_") + Shop.ToString()) ? TEXT("Shop/Sign_") + Shop.ToString() : SignFor(Tabs[Tab].Key);
	const float Medal = bShort ? 58.f : 74.f;
	TSharedRef<SHorizontalBox> Chips = SNew(SHorizontalBox);
	auto Add = [&](TSharedRef<SWidget> What) { Chips->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 9.f, 0.f)[Plate(What, Hex(TEXT("1C130C")), Hex(TEXT("8A6A30"), .6f), 13.f, FMargin(11.f, 4.f), 1.f)]; };
	Add(Coin(FText::AsNumber(Game->Hero().Gold).ToString() + TEXT("  Cinders"), 11, Hex(TEXT("FFE2A0"))));
	Add(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)[Picture(TEXT("Shop/Sign_up"), 17.f)] + SHorizontalBox::Slot().AutoWidth()[Words(FString::Printf(TEXT("%d/%d"), Game->Hero().Bag.Num(), Game->BagSpace()), 11, Plain)]);
	if (Shop == TEXT("gld"))
	{
		const UAshenGame::FRankName& Mine = UAshenGame::GuildRanks()[Game->GuildRank()];
		Add(Words(FString(TEXT("⬢  ")) + Mine.Name + TEXT(" rank"), 11, Hex(Mine.Colour), true));
	}
	if (Shop == TEXT("sup"))
	{
		Chips->AddSlot().AutoWidth().VAlign(VAlign_Center)[Words(TEXT("Special: ") + AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Game->Special()).DisplayName + TEXT(" -25%"), 11, Good)];
	}
	TSharedRef<SVerticalBox> Names = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(Title, bShort ? 19 : 22, FMath::Lerp(Glow, FLinearColor::White, .12f), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[Words(Keeper, 13, Plain, true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(7.f, 0.f, 0.f, 1.f)[Words(Role(Shop), 10, Hex(TEXT("D8C8A0")))]
		];
	if (!bShort && !Quote.IsEmpty())
	{
		Names->AddSlot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)
		[
			Plate(SNew(STextBlock).Text(FText::FromString(Quote)).Font(FCoreStyle::GetDefaultFontStyle("Italic", 11)).ColorAndOpacity(Hex(TEXT("E8D8B0"))).WrapTextAt(790.f), FLinearColor(0.f, 0.f, 0.f, .28f), Gilt.CopyWithNewOpacity(.4f), 6.f, FMargin(14.f, 5.f), 1.f)
		];
	}
	TSharedRef<SHorizontalBox> Row_ = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 0.f, 13.f, 0.f)
		[
			SNew(SBox).WidthOverride(Medal).HeightOverride(Medal)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Medal"))).ColorAndOpacity(Glow)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture(Sign, Medal * .4f, Hex(TEXT("FFF6E4")))]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)[Names];
	if (bShort)
	{
		Row_->AddSlot().AutoWidth().VAlign(VAlign_Center)[Chips];
	}
	Row_->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(10.f, 0.f, 6.f, 0.f)[Press(Plate(Words(TEXT("✕"), 12, Gold, true), Hex(TEXT("241810")), Gilt, 13.f, FMargin(10.f, 5.f), 1.f), [this] { OnClose.ExecuteIfBound(); })];
	TSharedRef<SVerticalBox> All = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Row_]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)[SNew(SBox).HeightOverride(16.f)[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)[SNew(SBox).WidthOverride(700.f).HeightOverride(24.f)[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Runes"))).ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, .4f))]]]];
	if (!bShort)
	{
		All->AddSlot().AutoHeight().Padding(0.f, 7.f, 0.f, 0.f)[Chips];
	}
	return All;
}

// ---- the ledger

void SAshenTrade::Ledger()
{
	if (Lists.IsEmpty())
	{
		Body->AddSlot().AutoHeight()[SAssignNew(ToolBox, SBox)];
	}
	FLedger& New = Lists.AddDefaulted_GetRef();
	Body->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[SAssignNew(New.Box, SVerticalBox)];
}

SAshenTrade::FLine& SAshenTrade::Ware(const FString& Icon, const FString& Name, const FLinearColor& Colour, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, const FString& Tip, bool bLit)
{
	if (Lists.IsEmpty())
	{
		Ledger();
	}
	FLedger& On = Lists.Last();
	FLine& New = On.Lines.AddDefaulted_GetRef();
	New.Key = FString::Printf(TEXT("%d|%d|%s"), Lists.Num(), On.Lines.Num(), *Name);
	New.Icon = Icon;
	New.Name = Name;
	New.Colour = Colour;
	New.Under = Under;
	New.Price = Price;
	New.bCan = bCan;
	New.Do = MoveTemp(Action);
	New.Tip = Tip;
	New.bLit = bLit;
	New.Verb = Verb;
	New.Worth = FCString::Atoi(*Price);
	return New;
}

SAshenTrade::FLine& SAshenTrade::Piece(const FAshenItem& Item, const FString& Under, const FString& Price, bool bCan, TFunction<void()> Action, bool bLit)
{
	FLine& New = Ware(IconOf(Item), Item.Name, RarityColor(Item.Rarity), Under, Price, bCan, MoveTemp(Action), FString(), bLit);
	New.Item = MakeShared<FAshenItem>(Item);
	New.Mid = FString::Printf(TEXT("L%d"), Item.Level);
	New.Level = Item.Level;
	New.Kind = Item.Slot == TEXT("Weapon") || Item.Slot == TEXT("Offhand") ? TEXT("Weapons") : Item.Slot == TEXT("Ring") || Item.Slot == TEXT("Amulet") ? TEXT("Jewelry") : TEXT("Armor");
	return New;
}

TSharedRef<SWidget> SAshenTrade::Row(const FLine& Line_)
{
	const FString Key = Line_.Key;
	const bool bOn = Key == Selected || Line_.bLit;
	const float Fade = Line_.bShut ? .5f : 1.f;
	const FLinearColor Hue = Line_.Colour * FLinearColor(Fade, Fade, Fade, 1.f);
	const FSlateBrush* Base = Box(bOn ? Hex(TEXT("4A300E")) : FMath::Lerp(Hex(TEXT("17100B")), Hue.CopyWithNewOpacity(1.f), .012f), bOn ? Gold : Hex(TEXT("2A1E14")), 7.f, bOn ? 2.f : 1.f);
	const FSlateBrush* Hot = Box(bOn ? Hex(TEXT("5A3C14")) : FMath::Lerp(Hex(TEXT("2A1D13")), Hue.CopyWithNewOpacity(1.f), .03f), bOn ? Gold : Gilt.CopyWithNewOpacity(.6f), 7.f, bOn ? 2.f : 1.f);
	const bool bCoins = Line_.Price.EndsWith(TEXT(" Cinders"));
	TSharedRef<SHorizontalBox> Inside = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(3.f)[SNew(SImage).Image(Box(Hue, Clear, 1.5f, 0.f))]];
	if (Line_.bTick)
	{
		const bool bTicked = Laid.Contains(Line_.Index);
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(7.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).WidthOverride(17.f).HeightOverride(17.f)[Plate(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Line_.bShut ? TEXT("🔒") : bTicked ? TEXT("✔") : TEXT(""), 8, Gold, true)], bTicked ? Hex(TEXT("5A3A10")) : Hex(TEXT("0C0806")), bTicked ? Gold : Line, 4.f, FMargin(0.f), 1.f)]
		];
	}
	Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 11.f, 0.f)
	[
		SNew(SBox).WidthOverride(38.f).HeightOverride(38.f)
		[
			Plate(Has(Line_.Icon) ? Picture(Line_.Icon, 34.f, FLinearColor(Fade, Fade, Fade)) : StaticCastSharedRef<SWidget>(SNew(SBox).Padding(5.f)[Picture(SignFor(Tabs[Tab].Key), 24.f)]), Hex(TEXT("0A0705")), Hue * .6f, 7.f, FMargin(2.f), 1.f)
		]
	];
	FString Short = Line_.Under;
	Short.ReplaceInline(TEXT("\n"), TEXT("   "));
	Inside->AddSlot().FillWidth(1.f).VAlign(VAlign_Center)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Line_.Name)).Font(FCoreStyle::GetDefaultFontStyle("Bold", 11)).ColorAndOpacity(FMath::Lerp(Hue, Hex(TEXT("FFF4E0")) * Fade, .45f)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]
		+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Short)).Font(AshenStyle::Font(Short, false, 8)).ColorAndOpacity(Dim * Fade).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]
	];
	if (!Line_.Mid.IsEmpty())
	{
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f)[Words(Line_.Mid, 10, Plain * Fade)];
	}
	if (!Line_.Price.IsEmpty())
	{
		FString Shown = Line_.Price;
		Shown.RemoveFromEnd(TEXT(" Cinders"));
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 8.f, 0.f)
		[
			SNew(SBox).MinDesiredWidth(74.f).HAlign(HAlign_Right)
			[
				Plate(bCoins ? Coin(Shown, 10, Line_.bCan ? Hex(TEXT("FFD890")) : Bad) : Words(Shown, 10, Line_.bCan ? Hex(TEXT("FFD890")) : Dim, true), Hex(TEXT("2A1E0E")), Line_.bCan ? Hex(TEXT("8A6A30")) : Hex(TEXT("5A3A2A")), 11.f, FMargin(8.f, 2.f), 1.f)
			]
		];
	}
	for (const TPair<FString, TFunction<void()>>& Each : Line_.Quick)
	{
		const bool bFirst = &Each == &Line_.Quick[0];
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)
		[
			Press(Plate(Words(Each.Key, 10, bFirst ? Hex(TEXT("1C0E04")) : Plain, bFirst), bFirst ? Hex(TEXT("D88A3A")) : Hex(TEXT("2A1C12")), bFirst ? Hex(TEXT("FFD090")) : Line, 12.f, FMargin(11.f, 4.f), 1.f), Each.Value)
		];
	}
	const TSharedRef<TWeakPtr<SButton>> Self = MakeShared<TWeakPtr<SButton>>();
	TSharedRef<SButton> Made_ = SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder")).ContentPadding(FMargin(0.f)).IsFocusable(false).Cursor(EMouseCursor::Hand)
		.OnHovered_Lambda([this, Which = &Line_] { Hovered = Which; if (CounterBox.IsValid()) { CounterBox->SetContent(Counter()); } })
		.OnUnhovered_Lambda([this, Which = &Line_] { if (Hovered == Which) { Hovered = nullptr; if (CounterBox.IsValid()) { CounterBox->SetContent(Counter()); } } })
		.OnClicked_Lambda([this, Key, bDirect = Line_.bDirect, bTick = Line_.bTick && !Line_.bShut, Index = Line_.Index, Do_ = Line_.Do]
		{
			AshenVoice::Play(Game.Get(), TEXT("ui"), .6f);
			if (bDirect)
			{
				Do_();
				return FReply::Handled();
			}
			if (bTick)
			{
				Laid.Contains(Index) ? (void)Laid.Remove(Index) : (void)Laid.Add(Index);
				Selected = Key;
			}
			else
			{
				Selected = Selected == Key ? FString() : Key;
			}
			Rebuild();
			return FReply::Handled();
		})
		[
			SNew(SBox).HeightOverride(48.f)
			[
				SNew(SBorder).Padding(FMargin(0.f, 2.f)).BorderImage_Lambda([Self, Base, Hot]() -> const FSlateBrush* { const TSharedPtr<SButton> Mine = Self->Pin(); return Mine.IsValid() && Mine->IsHovered() ? Hot : Base; })[Inside]
			]
		];
	*Self = Made_;
	return Made_;
}

void SAshenTrade::Fill()
{
	Hovered = nullptr;
	int32 Shown = 0;
	for (FLedger& Each : Lists)
	{
		Each.Box->ClearChildren();
		TArray<const FLine*> Rows;
		for (const FLine& Line_ : Each.Lines)
		{
			if ((Search.IsEmpty() || Line_.Name.Contains(Search)) && (Kind == TEXT("All") || Line_.Kind == Kind))
			{
				Rows.Add(&Line_);
			}
		}
		if (Order)
		{
			Rows.StableSort([this](const FLine& A, const FLine& B) { return Order == 1 ? A.Worth < B.Worth : Order == 2 ? A.Worth > B.Worth : Order == 3 ? A.Name < B.Name : A.Level > B.Level; });
		}
		for (const FLine* Line_ : Rows)
		{
			Each.Box->AddSlot().AutoHeight().Padding(0.f, 1.5f)[Row(*Line_)];
		}
		Shown += Rows.Num();
	}
	if (!Shown && Lists.Num())
	{
		Lists[0].Box->AddSlot().AutoHeight().Padding(4.f, 14.f)[Words(TEXT("Nothing here matches."), 11, Dim)];
	}
	if (CounterBox.IsValid())
	{
		CounterBox->SetContent(Counter());
	}
}

void SAshenTrade::Shelve()
{
	int32 Count = 0;
	bool bLevels = false, bPrices = false;
	TArray<TPair<FString, int32>> Kinds;
	for (const FLedger& Each : Lists)
	{
		for (const FLine& Line_ : Each.Lines)
		{
			++Count;
			bLevels |= Line_.Level > 0;
			bPrices |= Line_.Worth > 0;
			if (!Line_.Kind.IsEmpty())
			{
				TPair<FString, int32>* Found = Kinds.FindByPredicate([&Line_](const TPair<FString, int32>& One) { return One.Key == Line_.Kind; });
				Found ? (void)++Found->Value : (void)Kinds.Emplace(Line_.Kind, 1);
			}
		}
	}
	if (Kind != TEXT("All") && !Kinds.ContainsByPredicate([this](const TPair<FString, int32>& One) { return One.Key == Kind; }))
	{
		Kind = TEXT("All");
	}
	SearchBox.Reset();
	if (Count >= 6 && ToolBox.IsValid())
	{
		static const TCHAR* Orders[] = { TEXT("Shop order"), TEXT("Price: low to high"), TEXT("Price: high to low"), TEXT("Name"), TEXT("Level: highest") };
		TSharedRef<SVerticalBox> Tools_ = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 7.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					Plate(SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[Words(TEXT("⌕"), 13, Gilt, true)]
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SAssignNew(SearchBox, SEditableText).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11)).ColorAndOpacity(Plain).Text(FText::FromString(Search)).HintText(FText::FromString(FString::Printf(TEXT("Search %d items"), Count)))
							.OnTextChanged_Lambda([this](const FText& Text) { Search = Text.ToString().TrimStartAndEnd(); Fill(); })
						], Hex(TEXT("0C0806")), Hex(TEXT("6A4E26")), 15.f, FMargin(13.f, 5.f), 1.f)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(9.f, 0.f, 0.f, 0.f)
				[
					Press(SNew(SBox).WidthOverride(150.f)[Plate(Words(FString(Orders[Order]) + TEXT("   ▾"), 11, Plain), Hex(TEXT("0C0806")), Hex(TEXT("6A4E26")), 6.f, FMargin(11.f, 6.f), 1.f)], [this, bLevels, bPrices]
					{
						Order = (Order + 1) % 5;
						Order = (Order == 1 || Order == 2) && !bPrices ? 3 : Order == 4 && !bLevels ? 0 : Order;
						Rebuild();
					})
				]
			];
		if (Kinds.Num() > 1)
		{
			TSharedRef<SWrapBox> Pick = SNew(SWrapBox).PreferredSize(620.f).InnerSlotPadding(FVector2D(6.0, 5.0));
			Kinds.Insert(TPair<FString, int32>(TEXT("All"), Count), 0);
			for (const TPair<FString, int32>& Each : Kinds)
			{
				const bool bOn = Each.Key == Kind;
				Pick->AddSlot()[Press(Plate(Words(FString::Printf(TEXT("%s  %d"), *Each.Key.ToUpper(), Each.Value), 9, bOn ? Hex(TEXT("1C0E04")) : Plain, bOn), bOn ? Hex(TEXT("E0A850")) : Hex(TEXT("140D08")), bOn ? Hex(TEXT("FFE0A0")) : Line, 10.f, FMargin(11.f, 3.f), 1.f), [this, Name = Each.Key] { Kind = Name; Rebuild(); })];
			}
			Tools_->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Pick];
		}
		Tools_->AddSlot().AutoHeight().Padding(62.f, 0.f, 12.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Words(TEXT("ITEM"), 8, Dim)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 44.f, 0.f)[Words(ColumnMid, 8, Dim)]
			+ SHorizontalBox::Slot().AutoWidth()[Words(ColumnPrice, 8, Dim)]
		];
		ToolBox->SetContent(Tools_);
	}
	Fill();
}

TSharedRef<SWidget> SAshenTrade::Facts(const FAshenItem& Item)
{
	TSharedRef<SVerticalBox> All = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(Item.Name, 14, RarityColor(Item.Rarity), true, 262.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)[Words(FString::Printf(TEXT("%s %s  ·  item level %d"), RarityNames[FMath::Clamp(Item.Rarity, 0, 3)], *Item.SlotName(), Item.Level), 10, Plain)]
		+ SVerticalBox::Slot().AutoHeight()[Words(Item.WhoCanUse() + (Item.IsTwoHanded() ? TEXT("  ·  two-handed") : TEXT("")), 10, Item.UsableBy(Game->Hero().HeroClass) ? Dim : Bad, false, 262.f)];
	TArray<FString> Numbers;
	UAshenGame::Numbers(Item).ParseIntoArray(Numbers, TEXT(", "));
	TSharedRef<SWrapBox> Pills = SNew(SWrapBox).PreferredSize(262.f).InnerSlotPadding(FVector2D(4.0, 4.0));
	for (const FString& Each : Numbers)
	{
		Pills->AddSlot()[Pill(Each, Plain)];
	}
	All->AddSlot().AutoHeight().Padding(0.f, 6.f)[Pills];
	const bool bWorn = Game->Hero().Worn.ContainsByPredicate([&Item](const FAshenItem& Each) { return Each.Name == Item.Name && Each.Slot == Item.Slot && Each.Level == Item.Level; });
	if (Item.UsableBy(Game->Hero().HeroClass) && !bWorn)
	{
		const FAshenItem* Now = Game->Displaced(Item);
		All->AddSlot().AutoHeight().HAlign(HAlign_Left)[Pill(!Now ? FString(TEXT("Empty slot: free upgrade")) : Game->IsUpgrade(Item) ? FString(TEXT("▲ better than what you wear")) : FString(TEXT("▼ no better than what you wear")), !Now || Game->IsUpgrade(Item) ? Good : Hex(TEXT("D8906A")))];
		if (Now)
		{
			All->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[Words(TEXT("Worn: ") + Now->Name + TEXT("  ") + UAshenGame::Numbers(*Now), 9, Dim, false, 262.f)];
		}
	}
	All->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[Words(FString::Printf(TEXT("Enhance +%d/%d"), Item.Enhanced, UAshenGame::MostEnhanced(Item)), 10, Hex(TEXT("FF9A4A")))];
	if (Item.CrystalGrade > 0)
	{
		All->AddSlot().AutoHeight()[Words(FString::Printf(TEXT("%s Crystal, grade %d"), *AshenStyle::Said(Item.Crystal), Item.CrystalGrade), 10, ElementColor(Item.Crystal))];
	}
	if (!Item.Set.IsNone())
	{
		for (const FString& Each : Game->SetLines(Item.Set))
		{
			All->AddSlot().AutoHeight()[Words(Each, 9, Good, false, 262.f)];
		}
	}
	All->AddSlot().AutoHeight()[Words(FString::Printf(TEXT("Worth %dc when sold  ·  durability %.0f / %.0f"), FMath::Max(1, Item.Price / 4), FMath::Max(Item.Durability() - Item.Worn, 0.f), Item.Durability()), 9, Dim, false, 262.f)];
	return All;
}

TSharedRef<SWidget> SAshenTrade::Counter()
{
	const FLine* On = Hovered;
	for (const FLedger& Each : Lists)
	{
		for (const FLine& Line_ : Each.Lines)
		{
			On = On ? On : Line_.Key == Selected ? &Line_ : nullptr;
		}
	}
	TSharedRef<SVerticalBox> All = SNew(SVerticalBox);
	if (On)
	{
		const FLinearColor Hue = On->Colour;
		All->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 9.f)
		[
			SNew(SBox).WidthOverride(88.f).HeightOverride(88.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().Padding(-26.f)[SNew(SImage).Image(Seen(TEXT("Shop/Frame_Glow"))).ColorAndOpacity(Hue.CopyWithNewOpacity(.35f))]
				+ SOverlay::Slot()[Plate(Has(On->Icon) ? Picture(On->Icon, 74.f) : StaticCastSharedRef<SWidget>(SNew(SBox).Padding(14.f)[Picture(SignFor(Tabs[Tab].Key), 46.f)]), Hex(TEXT("0C0806")), Hue * .8f, 12.f, FMargin(6.f), 1.5f)]
			]
		];
		if (On->Item.IsValid())
		{
			All->AddSlot().AutoHeight()[Facts(*On->Item)];
			if (!On->Under.IsEmpty())
			{
				All->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[Words(On->Under, 10, Hex(TEXT("D8C8A0")), false, 262.f)];
			}
		}
		else
		{
			All->AddSlot().AutoHeight()[Words(On->Name, 14, Hue, true, 262.f)];
			All->AddSlot().AutoHeight().Padding(0.f, 3.f)[Words(On->Tip.IsEmpty() ? On->Under : On->Tip, 10, Plain, false, 262.f)];
		}
		if (On->Card)
		{
			All->AddSlot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)[On->Card()];
		}
		// What can be done with it, once it has been picked.
		if (On->Key == Selected && !On->bDirect)
		{
			TSharedRef<SWrapBox> Acts = SNew(SWrapBox).PreferredSize(266.f).InnerSlotPadding(FVector2D(6.0, 6.0));
			auto Act = [&](const FString& Label, bool bMain, TFunction<void()> What) { Acts->AddSlot()[SNew(SBox).WidthOverride(130.f)[Broad(Label, bMain, MoveTemp(What), 11)]]; };
			if (!On->Price.IsEmpty() && !On->bShut)
			{
				FString Amount = On->Price;
				const bool bCoins = Amount.RemoveFromEnd(TEXT(" Cinders"));
				Act(On->bCan ? bCoins ? FString::Printf(TEXT("%s %sc"), *On->Verb, *Amount) : Amount : bCoins ? FString::Printf(TEXT("Costs %sc"), *Amount) : FString(TEXT("Not yet")), On->bCan, On->bCan ? On->Do : [] {});
			}
			for (const TPair<FString, TFunction<void()>>& Each : On->More)
			{
				Act(Each.Key, false, Each.Value);
			}
			Act(TEXT("Close"), false, [this] { Selected.Reset(); Rebuild(); });
			All->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[Acts];
		}
		else if (!On->bDirect && !On->Price.IsEmpty() && Selected.IsEmpty())
		{
			All->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Words(TEXT("Click to choose it"), 9, Dim)];
		}
	}
	else
	{
		All->AddSlot().AutoHeight()[Words(TEXT("Hover an item to inspect it, or click it to put it on the counter."), 10, Dim, false, 262.f)];
	}
	if (CounterFoot)
	{
		All->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[CounterFoot()];
	}
	return SNew(SBox).MaxDesiredHeight(470.f)[SNew(SScrollBox) + SScrollBox::Slot()[All]];
}

TSharedRef<SWidget> SAshenTrade::Purse()
{
	TSharedRef<SWrapBox> Cells = SNew(SWrapBox).PreferredSize(270.f).InnerSlotPadding(FVector2D(4.0, 4.0));
	const TArray<FAshenItem>& Bag = Game->Hero().Bag;
	for (int32 Index = 0; Index < FMath::Max(Game->BagSpace(), Bag.Num()); ++Index)
	{
		const bool bHas = Bag.IsValidIndex(Index);
		TSharedRef<SWidget> Cell = SNew(SBox).WidthOverride(41.f).HeightOverride(41.f)[Plate(bHas ? Picture(IconOf(Bag[Index]), 34.f) : StaticCastSharedRef<SWidget>(SNew(SSpacer)), Hex(TEXT("1A120C")), bHas ? RarityColor(Bag[Index].Rarity) * .9f : Hex(TEXT("33251A")), 6.f, FMargin(2.f), 1.f)];
		if (bHas)
		{
			Cell->SetToolTip(SNew(SToolTip).BorderImage(Box(Well, Gilt, 8.f, 1.f))[Facts(Bag[Index])]);
		}
		Cells->AddSlot()[Cell];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Coin(FText::AsNumber(Game->Hero().Gold).ToString(), 13, Hex(TEXT("FFD890")))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(7.f, 0.f, 0.f, 1.f)[Words(TEXT("Cinders"), 10, Plain)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 4.f)[Words(TEXT("YOUR BAG"), 8, Dim)]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[Cells]];
}

// ---- the workbench, laid out as a blueprint table

void SAshenTrade::Craft()
{
	FAshenBench& Bench = Game->Bench;
	const FAshenCharacter& Who = Game->Hero();
	const TCHAR* Slots[] = { TEXT("Weapon"), TEXT("Offhand"), TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet"), TEXT("Cape"), TEXT("Ring"), TEXT("Amulet") };
	const TArray<FString> Patterns = Game->PatternsFor(Bench.Slot);
	if (Bench.Pattern.IsEmpty() || !Patterns.Contains(Bench.Pattern))
	{
		Game->LayOut(Bench.Slot, Patterns.Num() ? Patterns[0] : FString());
	}
	auto IconOfPattern = [this](const FString& Name) { FAshenItem Seen_; Seen_.Name = Seen_.Base = Name; return IconOf(Seen_); };
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);

	// What it is to be.
	TSharedRef<SHorizontalBox> Kinds = SNew(SHorizontalBox);
	FString SlotName;
	for (const TCHAR* Each : Slots)
	{
		const FName Slot(Each);
		FAshenItem Named;
		Named.Slot = Slot;
		const TArray<FString> Of = Game->PatternsFor(Slot);
		const bool bOn = Bench.Slot == Slot;
		SlotName = bOn ? Named.SlotName() : SlotName;
		Kinds->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 4.f, 0.f)
		[
			Press(Plate(SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture(Of.Num() ? IconOfPattern(Of[0]) : FString(), 32.f)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Named.SlotName(), 8, bOn ? Hex(TEXT("FFE9C0")) : Dim)],
				bOn ? Hex(TEXT("5A2A10")) : Hex(TEXT("1C130C")), bOn ? Hex(TEXT("FF8A3A")) : Line, 6.f, FMargin(2.f, 4.f), bOn ? 2.f : 1.f), [this, Slot, Of] { Made.Reset(); Game->LayOut(Slot, Of.Num() ? Of[0] : FString()); Rebuild(); })
		];
	}
	Left->AddSlot().AutoHeight()[Kinds];

	// Its pattern.
	TSharedRef<SWrapBox> Shapes = SNew(SWrapBox).PreferredSize(770.f).InnerSlotPadding(FVector2D(5.0, 5.0));
	Shapes->AddSlot()[SNew(SBox).Padding(FMargin(0.f, 7.f, 4.f, 0.f))[Words(TEXT("Pattern"), 11, Plain)]];
	int32 Unknown = 0;
	for (const FString& Pattern : Patterns)
	{
		const bool bKnown = Game->KnowsPattern(Bench.Slot, Pattern), bOn = Bench.Pattern == Pattern;
		Unknown += !bKnown && !bOn ? 1 : 0;
		if (bKnown || bOn || bAllPatterns)
		{
			Shapes->AddSlot()[Press(Plate(Words(bKnown ? Pattern : TEXT("🔒 ") + Pattern, 10, bOn ? Hex(TEXT("FFE9C0")) : bKnown ? Plain : Dim, bOn), bOn ? Hex(TEXT("5A2A10")) : Hex(TEXT("1C130C")), bOn ? Hex(TEXT("FF8A3A")) : Line, 6.f, FMargin(11.f, 5.f), 1.f), [this, Pattern] { Made.Reset(); Game->LayOut(Game->Bench.Slot, Pattern); Rebuild(); })];
		}
	}
	if (Unknown)
	{
		Shapes->AddSlot()[Press(Plate(Words(bAllPatterns ? FString(TEXT("Hide locked patterns")) : FString::Printf(TEXT("+ %d locked"), Unknown), 10, Gold), Clear, Gilt.CopyWithNewOpacity(.5f), 6.f, FMargin(11.f, 5.f), 1.f), [this] { bAllPatterns = !bAllPatterns; Rebuild(); })];
	}
	Left->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 6.f)[Shapes];
	if (!Bench.Pattern.IsEmpty() && !Game->KnowsPattern(Bench.Slot, Bench.Pattern))
	{
		Left->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			Plate(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(TEXT("You have not learned this pattern. Salvage one, wear one, or study it here."), 10, Hex(TEXT("FFC890")), false, 520.f)]
				+ SHorizontalBox::Slot().AutoWidth()[Button(FString::Printf(TEXT("Study it for %dc"), Game->PatternPrice()), Who.Gold >= Game->PatternPrice(), [this] { Do([this] { return Game->LearnPattern(Game->Bench.Slot, Game->Bench.Pattern) ? TEXT("Learned: ") + Game->Bench.Pattern : FString(TEXT("Not enough Cinders")); }); })],
				Hex(TEXT("2E1A0C")), Hex(TEXT("C8641E")), 7.f, FMargin(11.f, 7.f), 1.f)
		];
	}

	// A card for every part, with everything it could be made of.
	const float CareTimes[] = { 1.f, 1.5f, 2.f, 3.f };
	const float Times = CareTimes[FMath::Clamp(Bench.Care, 0, 3)];
	const TArray<FAshenForgePart> Parts = UAshenGame::PartsOf(Bench.Slot, Bench.Pattern);
	TSharedRef<SWrapBox> Cards = SNew(SWrapBox).PreferredSize(790.f).InnerSlotPadding(FVector2D(8.0, 8.0));
	TArray<SBlueprint::FNote> Notes;
	TSharedRef<SHorizontalBox> Strip = SNew(SHorizontalBox);
	for (const FAshenForgePart& Part : Parts)
	{
		const FName Key(Part.Key);
		const FName* Chosen = Bench.Parts.Find(Key);
		const FAshenMaterial* Stuff_ = Chosen ? UAshenGame::MaterialOf(*Chosen) : nullptr;
		const int32 Need = FMath::CeilToInt(Part.Count * Times);
		const FLinearColor Hue = Stuff_ ? Hex(Stuff_->Colour) : Hex(TEXT("5A4A3A"));
		Notes.Add({ Part.Name, Stuff_ ? FString(Stuff_->Name) : Part.bExtra ? FString(TEXT("(optional)")) : FString(TEXT("— choose —")), Stuff_ != nullptr });
		Strip->AddSlot().FillWidth(Part.Count)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Stuff_ ? Hue : Hue.CopyWithNewOpacity(.2f))];
		TArray<FString> Sorts;
		FString(Part.Sorts).ParseIntoArray(Sorts, TEXT(","));
		TSharedRef<SWrapBox> Offered = SNew(SWrapBox).PreferredSize(362.f).InnerSlotPadding(FVector2D(4.0, 4.0));
		for (const FAshenMaterial& Each : UAshenGame::Materials())
		{
			if (Sorts.Contains(Each.Sort()))
			{
				const FName Id(Each.Key);
				const int32 Have = Game->Have(Id);
				Offered->AddSlot()[Stuff(Each, Chosen && *Chosen == Id, Have >= Need, [this, Key, Id]
				{
					Made.Reset();
					const FName* Now = Game->Bench.Parts.Find(Key);
					Now && *Now == Id ? (void)Game->Bench.Parts.Remove(Key) : (void)Game->Bench.Parts.Add(Key, Id);
					Rebuild();
				}, FString::Printf(TEXT("%s, tier %d\n%s\nYou have %d. This part needs %d."), Each.Name, Each.Tier(), Each.About, Have, Need))];
			}
		}
		FString SortWords = Sorts.Num() ? Sorts[0].Left(1).ToUpper() + Sorts[0].Mid(1) : FString();
		for (int32 Index = 1; Index < Sorts.Num(); ++Index)
		{
			SortWords += TEXT(" / ") + Sorts[Index].Left(1).ToUpper() + Sorts[Index].Mid(1);
		}
		Cards->AddSlot()
		[
			SNew(SBox).WidthOverride(388.f).MinDesiredHeight(112.f)
			[
				Plate(SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 9.f, 0.f)[SNew(SBox).WidthOverride(4.f)[SNew(SImage).Image(Box(Hue, Clear, 2.f, 0.f))]]
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f)[Words(Part.Name, 13, Gold, true)]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(FString::Printf(TEXT("%s · ×%d%s%s"), *SortWords, Need, Part.bMain ? TEXT(" · main") : TEXT(""), Part.bExtra ? TEXT(" · optional") : TEXT("")), 9, Dim)]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[Stuff_ ? Picture(IconOf(FName(Stuff_->Key)), 28.f) : StaticCastSharedRef<SWidget>(SNew(SBox).WidthOverride(28.f).HeightOverride(28.f))]
							+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
							[
								Stuff_ ? StaticCastSharedRef<SWidget>(SNew(SVerticalBox)
									+ SVerticalBox::Slot().AutoHeight()[Words(Stuff_->Name, 11, Plain, true)]
									+ SVerticalBox::Slot().AutoHeight()[Words(FString::Printf(TEXT("%d/%d"), Game->Have(*Chosen), Need), 9, Game->Have(*Chosen) >= Need ? Good : Bad)])
								: Words(Part.bExtra ? TEXT("(none)") : TEXT("Choose a material"), 10, Dim)
							]
						]
						+ SVerticalBox::Slot().AutoHeight()[Offered]
					], Hex(TEXT("16100B")), Part.bMain ? Hex(TEXT("FF9A3A"), .5f) : Line, 8.f, FMargin(9.f, 7.f), 1.f)
			]
		];
	}
	Left->AddSlot().AutoHeight()[Cards];

	// What goes into it besides.
	TSharedRef<SWrapBox> Infusions = SNew(SWrapBox).PreferredSize(362.f).InnerSlotPadding(FVector2D(4.0, 4.0));
	TSharedRef<SWrapBox> Catalysts = SNew(SWrapBox).PreferredSize(362.f).InnerSlotPadding(FVector2D(4.0, 4.0));
	int32 Inf = 0, Cat = 0;
	for (const FAshenMaterial& Each : UAshenGame::Materials())
	{
		const FString Sort = Each.Sort();
		const FName Id(Each.Key);
		const int32 Have = Game->Have(Id);
		if ((Sort == TEXT("part") || Sort == TEXT("trophy")) && Have > 0 && ++Inf)
		{
			Infusions->AddSlot()[Stuff(Each, Bench.Infusion == Id, Have >= 3, [this, Id] { Made.Reset(); Game->Bench.Infusion = Game->Bench.Infusion == Id ? NAME_None : Id; Rebuild(); }, FString::Printf(TEXT("%s\n%s\nYou have %d. An infusion takes 3."), Each.Name, Each.About, Have))];
		}
		else if (Sort == TEXT("essence") && Have > 0 && ++Cat)
		{
			Catalysts->AddSlot()[Stuff(Each, Bench.Catalyst == Id, true, [this, Id] { Made.Reset(); Game->Bench.Catalyst = Game->Bench.Catalyst == Id ? NAME_None : Id; Rebuild(); }, FString::Printf(TEXT("%s\n%s"), Each.Name, Each.About))];
		}
	}
	auto Pane = [this](const TCHAR* Name, const TCHAR* Small, TSharedRef<SWidget> What)
	{
		return SNew(SBox).WidthOverride(388.f)[Plate(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(Name, 12, Plain, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f, 0.f, 5.f)[Words(Small, 9, Dim)]
			+ SVerticalBox::Slot().AutoHeight()[What], Hex(TEXT("16100B")), Line, 8.f, FMargin(11.f, 8.f), 1.f)];
	};
	Left->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[Pane(TEXT("Infusion"), TEXT("3 monster parts of one kind add their essence"), Inf ? StaticCastSharedRef<SWidget>(Infusions) : Words(TEXT("Collect 3 of a monster part to infuse it."), 9, Dim))]
		+ SHorizontalBox::Slot().AutoWidth()[Pane(TEXT("Catalyst"), TEXT("sets the lowest rarity"), Cat ? StaticCastSharedRef<SWidget>(Catalysts) : Words(TEXT("Salvage Magic or better gear for essences."), 9, Dim))]
	];
	TSharedRef<SHorizontalBox> Cares = SNew(SHorizontalBox);
	const TCHAR* CareNames[] = { TEXT("Standard"), TEXT("Careful   ×1.5"), TEXT("Meticulous   ×2"), TEXT("Masterwork   ×3") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const bool bOn = Bench.Care == Index;
		Cares->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 5.f, 0.f)[Press(Plate(Words(CareNames[Index], 10, bOn ? Hex(TEXT("FFE9C0")) : Plain, bOn), bOn ? Hex(TEXT("6A3010")) : Hex(TEXT("1C130C")), bOn ? Hex(TEXT("FF9A4A")) : Line, 6.f, FMargin(9.f, 5.f), 1.f), [this, Index] { Made.Reset(); Game->Bench.Care = Index; Rebuild(); })];
	}
	Left->AddSlot().AutoHeight().Padding(0.f, 8.f, 6.f, 0.f)
	[
		Plate(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 5.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)[Words(TEXT("How carefully?"), 12, Plain, true)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8.f, 0.f, 0.f, 1.f)[Words(Bench.Care ? TEXT("More stock and a higher fee, for finer work and better odds") : TEXT("Standard work: the listed materials and fee"), 9, Dim)]
			]
			+ SVerticalBox::Slot().AutoHeight()[Cares], Hex(TEXT("16100B")), Line, 8.f, FMargin(11.f, 8.f), 1.f)
	];

	// The drawing, and what will come of it.
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	const FAshenItem Shown = Made.IsValid() ? *Made : Game->BenchPiece(1, false);
	FString File;
	for (const TCHAR Letter : Bench.Pattern) { if (FChar::IsAlnum(Letter)) { File.AppendChar(Letter); } }
	const FString Plan = Bench.Slot.ToString() + TEXT("_") + File;
	Right->AddSlot().FillHeight(1.f)
	[
		SNew(SBlueprint).Front(Has(TEXT("Blueprints/BpA_") + Plan) ? Seen(TEXT("Blueprints/BpA_") + Plan) : nullptr).Side(Has(TEXT("Blueprints/BpB_") + Plan) ? Seen(TEXT("Blueprints/BpB_") + Plan) : nullptr)
		.Paper(Box(Hex(TEXT("1A4A86")), Hex(TEXT("8AB8E8")), 8.f, 1.5f)).Chalk(ChalkOf(Plan)).Notes(Notes).Slot(SlotName).Pattern(Bench.Pattern).Smith(Who.Name.IsEmpty() ? FString(TEXT("You")) : Who.Name).Level(Shown.Level).Sheet(Who.Recipes.Num() + 1)
	];
	TArray<FString> Numbers;
	UAshenGame::Numbers(Shown).ParseIntoArray(Numbers, TEXT(", "));
	TSharedRef<SWrapBox> Pills = SNew(SWrapBox).PreferredSize(620.f).InnerSlotPadding(FVector2D(5.0, 5.0));
	for (const FString& Each : Numbers)
	{
		Pills->AddSlot()[Pill(Each, Plain)];
	}
	float Odds[4], Fine = 0.f;
	Game->BenchOdds(Odds, Fine);
	auto Bar = [this](const TCHAR* Name, TArray<TPair<float, FLinearColor>> Shares, TSharedRef<SWidget> Told)
	{
		TSharedRef<SHorizontalBox> Whole = SNew(SHorizontalBox);
		for (const TPair<float, FLinearColor>& Each : Shares)
		{
			if (Each.Key > .001f)
			{
				Whole->AddSlot().FillWidth(Each.Key)[SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Each.Value)];
			}
		}
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(66.f)[Words(Name, 11, Plain)]]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 3.f)[SNew(SBox).HeightOverride(8.f)[Whole]]
				+ SVerticalBox::Slot().AutoHeight()[Told]
			];
	};
	TSharedRef<SHorizontalBox> Rarities = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Rarities->AddSlot().AutoWidth().Padding(0.f, 0.f, 14.f, 0.f)[Words(FString::Printf(TEXT("%s %.*f%%"), RarityNames[Index], Index == 3 ? 1 : 0, Odds[Index] * 100.f), 9, RarityColor(Index), true)];
	}
	const FString Trouble = Game->BenchTrouble();
	TSharedRef<SVerticalBox> Result = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(Made.IsValid() ? (Shown.Fine ? TEXT("★ High quality!  ") : TEXT("Forged:  ")) + Shown.Name : Shown.Name, 16, Made.IsValid() ? RarityColor(Shown.Rarity) : Hex(TEXT("FF9A4A")), true, 620.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f, 0.f, 6.f)[Words(Made.IsValid() ? FString(TEXT("In your bag now.")) : FString::Printf(TEXT("item level %d  ·  shown as a Magic piece  ·  crafting expertise %d, %d / %d%s"), Shown.Level, Who.CraftLevel, Who.CraftExperience, 60 + Who.CraftLevel * 30, Game->BenchFinds().Num() ? TEXT("  ·  ✨ something about this combination stirs the forge…") : TEXT("")), 9, Dim, false, 620.f)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 7.f)[SNew(SBox).HeightOverride(8.f)[Strip]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[Pills]
		+ SVerticalBox::Slot().AutoHeight()[Bar(TEXT("Rarity"), { { Odds[0], RarityColor(0) }, { Odds[1], RarityColor(1) }, { Odds[2], RarityColor(2) }, { Odds[3], RarityColor(3) } }, Rarities)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 9.f)[Bar(TEXT("Quality"), { { 1.f - Fine, Hex(TEXT("8A8478")) }, { Fine, Hex(TEXT("FFD23A")) } }, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 14.f, 0.f)[Words(FString::Printf(TEXT("Normal %.0f%%"), (1.f - Fine) * 100.f), 9, Dim)]
			+ SHorizontalBox::Slot().AutoWidth()[Words(FString::Printf(TEXT("High Quality ★ %.0f%%"), Fine * 100.f), 9, Hex(TEXT("FFD23A")), true)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f, 0.f, 0.f)[Words(TEXT("(+20% stats)"), 9, Dim)])]
		+ SVerticalBox::Slot().AutoHeight()[Broad(Trouble.IsEmpty() ? FString::Printf(TEXT("⚒  %s  ·  %dc"), Made.IsValid() ? TEXT("Forge another") : TEXT("Forge"), Game->BenchFee()) : Trouble, Trouble.IsEmpty(), [this]
		{
			const int32 Before = Game->Hero().Bag.Num();
			const FString Said = Game->Forge();
			if (Game->Hero().Bag.Num() > Before)
			{
				Made = MakeShared<FAshenItem>(Game->Hero().Bag.Last());
				React(Made->Fine || Made->Rarity >= 2 ? TEXT("great") : TEXT("forge"));
				AshenVoice::Play(Game.Get(), Made->Fine || Made->Rarity >= 2 ? TEXT("master") : TEXT("block"));
			}
			Notice = Said;
			OnChanged.ExecuteIfBound();
			Rebuild();
		}, 14)];
	Right->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[Plate(Result, Hex(TEXT("16100B")), Hex(TEXT("FF8A3A"), .85f), 9.f, FMargin(14.f, 10.f), 1.5f)];

	Body->AddSlot().FillHeight(1.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(808.f)[SNew(SScrollBox) + SScrollBox::Slot()[Left]]]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f)[Right]
	];
}

TWeakPtr<SAshenTrade> SAshenTrade::Open_;

FString SAshenTrade::Poke(const FString& What)
{
	const TSharedPtr<SAshenTrade> Mine = Open_.Pin();
	if (!Mine.IsValid())
	{
		return TEXT("no window");
	}
	FString Verb_ = What, Rest;
	What.Split(TEXT(" "), &Verb_, &Rest);
	auto Chosen = [&]() -> const FLine*
	{
		for (const FLedger& Each : Mine->Lists) { for (const FLine& Line_ : Each.Lines) { if (Line_.Key == Mine->Selected) { return &Line_; } } }
		return nullptr;
	};
	if (Verb_ == TEXT("say")) { Mine->Choose(FCString::Atoi(*Rest)); }
	else if (Verb_ == TEXT("pick"))
	{
		for (const FLedger& Each : Mine->Lists)
		{
			for (const FLine& Line_ : Each.Lines)
			{
				if (Line_.Name.Contains(Rest))
				{
					Mine->Selected = Line_.Key;
					if (Line_.bTick && !Line_.bShut) { Mine->Laid.Add(Line_.Index); }
					Mine->Rebuild();
					return TEXT("picked");
				}
			}
		}
		return TEXT("not there");
	}
	else if (Verb_ == TEXT("do")) { if (const FLine* On = Chosen()) { const TFunction<void()> Do_ = On->Do; Do_(); } }
	else if (Verb_ == TEXT("more")) { if (const FLine* On = Chosen(); On && On->More.IsValidIndex(FCString::Atoi(*Rest))) { const TFunction<void()> Do_ = On->More[FCString::Atoi(*Rest)].Value; Do_(); } }
	else if (Verb_ == TEXT("tab")) { for (int32 Index = 0; Index < Mine->Tabs.Num(); ++Index) { if (Mine->Tabs[Index].Key == Rest) { Mine->Go(Index); break; } } }
	else if (Verb_ == TEXT("kind")) { Mine->Kind = Rest; Mine->Rebuild(); }
	else if (Verb_ == TEXT("find")) { Mine->Search = Rest; Mine->Rebuild(); }
	else if (Verb_ == TEXT("forge")) { const int32 Had = Mine->Game->Hero().Bag.Num(); const FString Said = Mine->Game->Forge(); if (Mine->Game->Hero().Bag.Num() > Had) { Mine->Made = MakeShared<FAshenItem>(Mine->Game->Hero().Bag.Last()); } Mine->Rebuild(); return Said; }
	return FString::Printf(TEXT("gold %d bag %d | %s"), Mine->Game->Hero().Gold, Mine->Game->Hero().Bag.Num(), *Mine->Notice);
}
