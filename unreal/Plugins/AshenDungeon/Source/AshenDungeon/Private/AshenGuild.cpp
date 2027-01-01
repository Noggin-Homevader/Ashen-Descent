#include "AshenSave.h"

#include "AshenData.h"

// The Adventurers' Guild and the Beast Pen, by Ashen Descent's rules: notices, ranks, the store, bounties for the
// bestiary, and the raising of companions.

namespace
{
	const TCHAR* Givers[] = { TEXT("the miners' union"), TEXT("a worried farmer"), TEXT("the town watch"), TEXT("the alchemist"), TEXT("a travelling scholar"), TEXT("the guild master"),
		TEXT("a grieving widow"), TEXT("the temple"), TEXT("a noble's steward"), TEXT("the smith") };
	const TCHAR* Lost[] = { TEXT("a lost squire"), TEXT("a cartographer"), TEXT("a young cleric"), TEXT("a merchant's son"), TEXT("a scout of the watch"), TEXT("an apprentice mage") };

	struct FStory { const TCHAR* Kind; const TCHAR* Title; const TCHAR* Text; };
	const FStory Stories[] = {
		{ TEXT("kill"), TEXT("Cull the {P}"), TEXT("{G} reports {p} swarming the halls below. Thin them out.") },
		{ TEXT("kill"), TEXT("{S} Infestation"), TEXT("The lower galleries crawl with {p}. The guild wants them gone before they reach the mines.") },
		{ TEXT("kill"), TEXT("Purge of the {P}"), TEXT("{G} lost a patrol to {p}. Pay them back in kind.") },
		{ TEXT("kill"), TEXT("The {S} Problem"), TEXT("Nobody sleeps in the lower town while the {p} keep howling. Make it quiet.") },
		{ TEXT("elite"), TEXT("Champions of the Deep"), TEXT("The guild pays well for every commander, unique beast or mutant brought down. Bring proof.") },
		{ TEXT("elite"), TEXT("Heads of the Pack"), TEXT("Kill the leaders and the rest scatter. {G} wants the strong ones dead.") },
		{ TEXT("elite"), TEXT("Proof of Valor"), TEXT("Anyone can kill a rat. Bring down something that commands.") },
		{ TEXT("boss"), TEXT("The Warden Must Fall"), TEXT("The guardian below has turned back three parties. Be the fourth, and the last.") },
		{ TEXT("boss"), TEXT("Crown of the Depths"), TEXT("{G} wants a floor's guardian dead and its trophy on the guild wall.") },
		{ TEXT("gather"), TEXT("Gather {I}"), TEXT("{G} needs {i} from the dungeon. Look for it on the floors below.") },
		{ TEXT("gather"), TEXT("{I}, Wanted"), TEXT("The stores are empty of {i}. Bring back a full satchel.") },
		{ TEXT("deliver"), TEXT("Supply Run: {I}"), TEXT("The guild stores are low on {i}. They are taken when you hand the notice in.") },
		{ TEXT("deliver"), TEXT("Quartermaster's Request"), TEXT("Bring {i} to the quartermaster, no questions asked.") },
		{ TEXT("descend"), TEXT("Expedition: Floor {F}"), TEXT("The cartographers want the deeper floors charted. Push on and come back to tell of it.") },
		{ TEXT("descend"), TEXT("Deeper Still"), TEXT("{G} wants proof someone can reach floor {F} and walk back out.") },
		{ TEXT("rescue"), TEXT("Rescue {W}"), TEXT("{W} went down and never came back. Last seen around floor {F}. Find them.") },
		{ TEXT("rescue"), TEXT("Lost Below"), TEXT("The family of {W} is paying. They were last seen near floor {F}.") } };

	FString Capital(FString Text)
	{
		if (Text.Len())
		{
			Text[0] = FChar::ToUpper(Text[0]);
		}
		return Text;
	}

	FString Many(const FString& One)
	{
		return One.EndsWith(TEXT("s")) ? One : One.EndsWith(TEXT("f")) ? One.LeftChop(1) + TEXT("ves") : One.EndsWith(TEXT("y")) ? One.LeftChop(1) + TEXT("ies") : One + TEXT("s");
	}

	FName Lineup(int32 Floor)
	{
		Floor = Floor % 10 == 0 ? Floor - 1 : Floor;
		if (Floor > 29)
		{
			Floor = 21 + (Floor - 21) % 9;
			Floor += Floor % 10 == 0 ? 1 : 0;
		}
		return FName(*FString::Printf(TEXT("F%d"), FMath::Max(Floor, 1)));
	}
}

const TArray<UAshenGame::FRankName>& UAshenGame::GuildRanks()
{
	static const TArray<FRankName> Ranks = {
		{ TEXT("Copper"), 0, TEXT("C87A4A"), TEXT("3 quest places. Easy and standard contracts.") },
		{ TEXT("Iron"), 150, TEXT("9AA0A8"), TEXT("+5% experience from monsters. Elite hunts and rescues.") },
		{ TEXT("Silver"), 450, TEXT("E8EEF4"), TEXT("4 quest places. Boss bounties and three-star notices. Quests pay 10% more.") },
		{ TEXT("Gold"), 1000, TEXT("F0C040"), TEXT("A Greater Healing Potion each time you return to town. Quests pay 20% more.") },
		{ TEXT("Mithril"), 2000, TEXT("9FE0FF"), TEXT("5 quest places. Elite contracts that pay in crystals. +10% experience.") },
		{ TEXT("Adamant"), 3600, TEXT("D080FF"), TEXT("Quests pay 35% more. Motes drop more often.") },
		{ TEXT("Starmetal"), 6000, TEXT("A8C8FF"), TEXT("6 quest places. +15% experience. Quests pay 50% more.") } };
	return Ranks;
}

int32 UAshenGame::GuildRank()
{
	int32 Rank_ = 0;
	for (int32 Index = 0; Index < GuildRanks().Num(); ++Index)
	{
		Rank_ = Hero().Standing >= GuildRanks()[Index].Needs ? Index : Rank_;
	}
	return Rank_;
}

void UAshenGame::PostQuests()
{
	FAshenCharacter& Who = Hero();
	const int32 Standing = GuildRank(), Floor = FMath::Max(Who.DeepestFloor, 1);
	TArray<const TCHAR*> Kinds = { TEXT("kill"), TEXT("kill"), TEXT("gather"), TEXT("deliver"), TEXT("descend") };
	if (Standing >= 1) Kinds.Append({ TEXT("elite"), TEXT("rescue") });
	if (Standing >= 2 && Floor >= 2) Kinds.Add(TEXT("boss"));
	const int32 Count = 4 + FMath::Min(Standing, 3);
	Who.Board.Reset();
	TMap<FString, int32> UsedKinds;
	for (int32 Tries = 0; Who.Board.Num() < Count && Tries < 80; ++Tries)
	{
		const FString Kind = Kinds[FMath::RandHelper(Kinds.Num())];
		if (UsedKinds.FindRef(Kind) >= (Kind == TEXT("kill") || Kind == TEXT("gather") ? 2 : 1))
		{
			continue;
		}
		FAshenQuest Quest;
		Quest.Kind = FName(*Kind);
		Quest.Stars = FMath::Clamp(1 + (Who.Board.Num() * (1 + FMath::Min(Standing, 2))) / Count + (Standing >= 3 ? 1 : 0), 1, Standing >= 4 && Who.Board.Num() == Count - 1 ? 4 : 3);
		const int32 Stars = Quest.Stars;
		const FString Giver = Givers[FMath::RandHelper(UE_ARRAY_COUNT(Givers))];
		FString RaceName, Thing, Person;
		if (Kind == TEXT("kill"))
		{
			TArray<FName> Races;
			for (int32 Ahead = 0; Ahead < 5; ++Ahead)
			{
				Races.Append(AshenData::Row<FAshenFloorRow>(TEXT("DT_Floors"), Lineup(Floor + Ahead)).Races);
			}
			if (Races.IsEmpty())
			{
				continue;
			}
			Quest.Target = Races[FMath::RandHelper(Races.Num())];
			RaceName = AshenData::Row<FAshenRaceRow>(TEXT("DT_Races"), Quest.Target).DisplayName;
			Quest.Need = FMath::RoundToInt((5 + Stars * 4 + FMath::RandHelper(4)) * (1.f + 0.15f * Standing));
			Quest.Goal = FString::Printf(TEXT("Slay %d %s"), Quest.Need, *Many(RaceName).ToLower());
		}
		else if (Kind == TEXT("elite"))
		{
			Quest.Need = 1 + Stars;
			Quest.Goal = FString::Printf(TEXT("Defeat %d commanders or mutants"), Quest.Need);
		}
		else if (Kind == TEXT("boss"))
		{
			Quest.Goal = FString::Printf(TEXT("Slay the Guardian of floor %d"), FMath::DivideAndRoundUp(Floor + 1, 10) * 10);
		}
		else if (Kind == TEXT("gather") || Kind == TEXT("deliver"))
		{
			const bool bGather = Kind == TEXT("gather");
			TArray<const FAshenMaterial*> Things;
			for (const FAshenMaterial& Each : Materials())
			{
				const FString Sort = Each.Sort();
				if (bGather ? Each.Tier() <= TierOf(Floor) && (Sort.StartsWith(TEXT("herb")) || ((Sort == TEXT("metal") || Sort == TEXT("wood")))) : Sort == TEXT("part") && Each.Tier() == 1)
				{
					Things.Add(&Each);
				}
			}
			const FAshenMaterial* Pick = Things[FMath::RandHelper(Things.Num())];
			Quest.Target = Pick->Key;
			Thing = Pick->Name;
			Quest.Need = FMath::RoundToInt((3 + Stars * (bGather ? 2 : 3)) * (1.f + 0.15f * Standing));
			Quest.Goal = FString::Printf(TEXT("%s %d %s"), bGather ? TEXT("Collect") : TEXT("Bring"), Quest.Need, Pick->Name);
		}
		else if (Kind == TEXT("descend"))
		{
			Quest.Floor = Floor + 1 + Stars;
			Quest.Goal = FString::Printf(TEXT("Reach floor %d"), Quest.Floor);
		}
		else
		{
			Quest.Floor = Floor + FMath::RandHelper(Stars + 1);
			Person = Lost[FMath::RandHelper(UE_ARRAY_COUNT(Lost))];
			Quest.Goal = FString::Printf(TEXT("Find %s on floor %d"), *Person, Quest.Floor);
		}
		TArray<const FStory*> Fits;
		for (const FStory& Story : Stories)
		{
			if (Kind == Story.Kind)
			{
				Fits.Add(&Story);
			}
		}
		const FStory& Story = *Fits[FMath::RandHelper(Fits.Num())];
		auto Fill = [&](FString Text)
		{
			Text.ReplaceInline(TEXT("{P}"), *Many(RaceName), ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{p}"), *Many(RaceName).ToLower(), ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{S}"), *RaceName, ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{G}"), *Capital(Giver), ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{I}"), *Thing, ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{i}"), *Thing.ToLower(), ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{F}"), *FString::FromInt(Quest.Floor), ESearchCase::CaseSensitive);
			Text.ReplaceInline(TEXT("{W}"), *Person, ESearchCase::CaseSensitive);
			return Capital(Text);
		};
		Quest.Title = Fill(Story.Title);
		Quest.Story = Fill(Story.Text);
		if (Who.Board.ContainsByPredicate([&](const FAshenQuest& Other) { return Other.Title == Quest.Title || (!Quest.Target.IsNone() && Other.Target == Quest.Target); })
			|| Who.Quests.ContainsByPredicate([&](const FAshenQuest& Other) { return Other.Title == Quest.Title; }))
		{
			continue;
		}
		const float Better = Standing >= 6 ? 1.5f : Standing >= 5 ? 1.35f : Standing >= 3 ? 1.2f : Standing >= 2 ? 1.1f : 1.f;
		Quest.Gold = FMath::RoundToInt((40 + Floor * 22) * (1.f + Stars * 0.7f) * Better / 5.f) * 5;
		Quest.Experience = FMath::RoundToInt(ExperienceFor(FMath::Max(Who.Level, 1)) * (0.08f + 0.06f * Stars) * Better);
		Quest.Standing = 10 + Stars * 15;
		TArray<const FAshenMaterial*> Wages;
		for (const FAshenMaterial& Each : Materials())
		{
			const FString Sort = Each.Sort();
			if (Each.Tier() == FMath::Min(5, TierOf(Floor) + (Stars >= 4 ? 1 : 0)) && (Sort == TEXT("metal") || Sort == TEXT("wood") || Sort == TEXT("leather") || Sort == TEXT("cloth") || Sort == TEXT("gem")))
			{
				Wages.Add(&Each);
			}
		}
		for (int32 Pay = 0; Pay < 1 + Stars; ++Pay)
		{
			const FAshenMaterial* Wage = Wages[FMath::RandHelper(Wages.Num())];
			Quest.Pays.FindOrAdd(Wage->Key) += Wage->Sort() == TEXT("gem") ? 1 : FMath::RandRange(2, 3);
		}
		if (Stars >= 2)
		{
			++Quest.Pays.FindOrAdd(Stars >= 4 ? TEXT("soul") : Stars == 3 ? TEXT("shard") : TEXT("dust"));
		}
		if (Kind == TEXT("kill") || Kind == TEXT("elite") || Kind == TEXT("boss"))
		{
			Quest.Pays.FindOrAdd(MoteOf(Elements()[FMath::RandHelper(Elements().Num())])) += 1 + Stars;
		}
		++UsedKinds.FindOrAdd(Kind);
		Who.Board.Add(Quest);
	}
	Who.Board.StableSort([](const FAshenQuest& A, const FAshenQuest& B) { return A.Stars < B.Stars; });
	Save();
}

FString UAshenGame::AcceptQuest(int32 Index)
{
	FAshenCharacter& Who = Hero();
	if (!Who.Board.IsValidIndex(Index))
	{
		return FString();
	}
	if (Who.Quests.Num() >= QuestPlaces())
	{
		return FString::Printf(TEXT("Your quest log is full (%d). A higher guild rank allows more."), QuestPlaces());
	}
	Who.Quests.Add(Who.Board[Index]);
	Who.Board.RemoveAt(Index);
	Save();
	return TEXT("Quest accepted: ") + Who.Quests.Last().Title;
}

FString UAshenGame::LeaveQuest(int32 Index)
{
	if (Hero().Quests.IsValidIndex(Index))
	{
		Hero().Quests.RemoveAt(Index);
		Save();
	}
	return TEXT("Quest abandoned");
}

int32 UAshenGame::QuestProgress(const FAshenQuest& Quest)
{
	if (Quest.Kind == TEXT("deliver"))
	{
		// Any grade of the part will do.
		int32 Held = 0;
		for (const TCHAR* Grade : { TEXT(""), TEXT("2"), TEXT("3") })
		{
			Held += Have(FName(*(Quest.Target.ToString() + Grade)));
		}
		return FMath::Min(Held, Quest.Need);
	}
	if (Quest.Kind == TEXT("descend"))
	{
		return Hero().DeepestFloor >= Quest.Floor ? Quest.Need : 0;
	}
	return FMath::Min(Quest.Done, Quest.Need);
}

FString UAshenGame::HandIn(int32 Index)
{
	FAshenCharacter& Who = Hero();
	if (!Who.Quests.IsValidIndex(Index) || !QuestDone(Who.Quests[Index]))
	{
		return FString();
	}
	const FAshenQuest Quest = Who.Quests[Index];
	Who.Quests.RemoveAt(Index);
	if (Quest.Kind == TEXT("deliver"))
	{
		int32 Left = Quest.Need;
		for (const TCHAR* Grade : { TEXT(""), TEXT("2"), TEXT("3") })
		{
			const FName Key(*(Quest.Target.ToString() + Grade));
			const int32 Take = FMath::Min(Left, Have(Key));
			Gain(Key, -Take);
			Left -= Take;
		}
	}
	const int32 Before = GuildRank();
	Who.Gold += Quest.Gold;
	Who.Standing += Quest.Standing;
	++Who.QuestsDone;
	for (const TPair<FName, int32>& Each : Quest.Pays)
	{
		Gain(Each.Key, Each.Value);
	}
	if (Quest.Stars >= 4)
	{
		++Who.Crystals.FindOrAdd(FName(*FString::Printf(TEXT("%s:%d"), *Elements()[FMath::RandHelper(Elements().Num())].ToString(), FMath::Clamp(TierOf(Who.DeepestFloor), 2, 5))));
	}
	Who.Experience += Quest.Experience;
	FString Said = FString::Printf(TEXT("%s: +%d Cinders, +%d experience, +%d standing"), *Quest.Title, Quest.Gold, Quest.Experience, Quest.Standing);
	while (Who.Experience >= ExperienceFor(Who.Level))
	{
		Who.Experience -= ExperienceFor(Who.Level);
		++Who.Level;
		++Who.SkillPoints;
		Said += FString::Printf(TEXT("   Level %d!"), Who.Level);
	}
	if (GuildRank() > Before)
	{
		Said += FString::Printf(TEXT("   ★ You are %s rank now!"), GuildRanks()[GuildRank()].Name);
	}
	Save();
	return Said;
}

FString UAshenGame::QuestNews(FName Kind, FName What, int32 Count)
{
	for (FAshenQuest& Quest : Hero().Quests)
	{
		if (Quest.Kind != Kind || Quest.Done >= Quest.Need || ((Kind == TEXT("kill") || Kind == TEXT("gather")) && Quest.Target != What))
		{
			continue;
		}
		Quest.Done += Count;
		if (Quest.Done >= Quest.Need)
		{
			return TEXT("✔ Quest complete: ") + Quest.Title + TEXT(". Return to the guild.");
		}
	}
	return FString();
}

TArray<UAshenGame::FGuildWare> UAshenGame::GuildStore()
{
	const int32 Prices[] = { 50, 85, 160, 320, 650 };
	TArray<FGuildWare> Wares;
	const float Off = 1.f - 0.03f * GuildRank();
	for (const FAshenMaterial& Each : Materials())
	{
		const FString Sort = Each.Sort();
		const int32 Tier = Each.Tier();
		int32 Dear = 0, Needs = 0;
		if (Sort == TEXT("part"))
		{
			const bool bRare = FCString::Strncmp(Each.Key, TEXT("ecto"), 4) == 0 || FCString::Strncmp(Each.Key, TEXT("sigil"), 5) == 0 || FCString::Strncmp(Each.Key, TEXT("rune"), 4) == 0;
			Dear = Tier == 1 ? (bRare ? 1 : 0) : Tier;
			Needs = Tier == 1 ? (bRare ? 1 : 0) : Tier;
		}
		else if (Sort == TEXT("elem"))
		{
			Dear = 1;
			Needs = 2;
		}
		else if (Sort == TEXT("essence") || Sort == TEXT("trophy"))
		{
			continue;
		}
		else
		{
			Dear = Tier >= 5 ? 4 : Tier - 1;
			Needs = Tier <= 2 ? Tier - 1 : Tier;
		}
		Wares.Add({ Each.Key, FMath::Max(50, FMath::RoundToInt(Prices[FMath::Clamp(Dear, 0, 4)] * Off / 5.f) * 5), Needs });
	}
	return Wares;
}

FString UAshenGame::BuyWare(FName Key, int32 Count)
{
	for (const FGuildWare& Ware : GuildStore())
	{
		if (Ware.Key != Key)
		{
			continue;
		}
		if (GuildRank() < Ware.Rank)
		{
			return FString::Printf(TEXT("Needs %s rank"), GuildRanks()[Ware.Rank].Name);
		}
		if (Hero().Gold < Ware.Price * Count)
		{
			return TEXT("Not enough Cinders");
		}
		Hero().Gold -= Ware.Price * Count;
		Gain(Key, Count);
		Save();
		return FString::Printf(TEXT("Bought %d %s"), Count, MaterialOf(Key)->Name);
	}
	return FString();
}

int32 UAshenGame::MasteredAt(FName Entry)
{
	return Entry.ToString().Contains(TEXT(":")) ? 15 : 50;
}

FString UAshenGame::ClaimBounty(FName Entry)
{
	FAshenCharacter& Who = Hero();
	if (Who.Bounties.Contains(Entry) || Who.Slain.FindRef(Entry) < MasteredAt(Entry))
	{
		return FString();
	}
	const bool bRace = !Entry.ToString().Contains(TEXT(":"));
	const int32 Tier = TierOf(Who.DeepestFloor), Gold = FMath::RoundToInt((bRace ? 400 : 150) * (1.f + Tier * 0.4f)), Fame = bRace ? 40 : 15;
	Who.Bounties.Add(Entry);
	Who.Gold += Gold;
	Who.Standing += Fame;
	Gain(bRace ? TEXT("shard") : TEXT("dust"), 1);
	Save();
	return FString::Printf(TEXT("Bestiary bounty: +%d Cinders, +%d standing"), Gold, Fame);
}

// ---- the companion

const TArray<UAshenGame::FPetGear>& UAshenGame::PetGear(bool bCollar)
{
	static const TArray<FPetGear> Barding = { { TEXT("Leather Barding"), 1, 250, 0.12f, 0.f, 0.05f }, { TEXT("Studded Barding"), 15, 1500, 0.25f, 0.f, 0.1f }, { TEXT("Iron Barding"), 35, 6000, 0.4f, 0.f, 0.15f },
		{ TEXT("Gilded Warplate"), 60, 20000, 0.6f, 0.f, 0.2f } };
	static const TArray<FPetGear> Collars = { { TEXT("Leather Collar"), 1, 200, 0.f, 0.1f, 0.f }, { TEXT("Spiked Collar"), 15, 1200, 0.f, 0.2f, 0.f }, { TEXT("Runed Collar"), 35, 5000, 0.f, 0.32f, 0.f },
		{ TEXT("Emberbound Collar"), 60, 18000, 0.f, 0.45f, 0.f } };
	return bCollar ? Collars : Barding;
}

const TArray<UAshenGame::FGraft>& UAshenGame::Grafts()
{
	static const TArray<FGraft> All = {
		{ TEXT("bull"), TEXT("head"), TEXT("Bull Head"), TEXT("tusk:30,hide:20"), TEXT("+12% damage"), 0.12f, 0.f, 0.f, 0.f },
		{ TEXT("wolf"), TEXT("head"), TEXT("Wolf Head"), TEXT("pelt:30,bone:15"), TEXT("+5% damage, +10% speed"), 0.05f, 0.1f, 0.f, 0.f },
		{ TEXT("skull"), TEXT("head"), TEXT("Bone Skull"), TEXT("bone:40,iron:10"), TEXT("+10% armour"), 0.f, 0.f, 0.1f, 0.f },
		{ TEXT("spider"), TEXT("head"), TEXT("Spider Mandibles"), TEXT("silk:30,gel:15"), TEXT("+8% damage, +6% health"), 0.08f, 0.f, 0.f, 0.06f },
		{ TEXT("claws"), TEXT("arms"), TEXT("Bear Claws"), TEXT("pelt:25,tusk:20"), TEXT("+15% damage"), 0.15f, 0.f, 0.f, 0.f },
		{ TEXT("golem"), TEXT("arms"), TEXT("Golem Fists"), TEXT("rune:25,iron:20"), TEXT("+8% damage, +8% armour"), 0.08f, 0.f, 0.08f, 0.f },
		{ TEXT("blades"), TEXT("arms"), TEXT("Bone Blades"), TEXT("bone:35,iron:15"), TEXT("+10% damage, +5% speed"), 0.1f, 0.05f, 0.f, 0.f },
		{ TEXT("wings"), TEXT("back"), TEXT("Bat Wings"), TEXT("wing:35,hide:15"), TEXT("+15% speed"), 0.f, 0.15f, 0.f, 0.f },
		{ TEXT("legs"), TEXT("back"), TEXT("Spider Legs"), TEXT("silk:30,bone:15"), TEXT("+8% speed, +6% damage"), 0.06f, 0.08f, 0.f, 0.f },
		{ TEXT("spikes"), TEXT("back"), TEXT("Bone Spikes"), TEXT("bone:35,tusk:10"), TEXT("+6% armour, +8% health"), 0.f, 0.f, 0.06f, 0.08f },
		{ TEXT("ecto"), TEXT("hide"), TEXT("Ectoplasm Veins"), TEXT("ecto:35,gel:10"), TEXT("+15% health"), 0.f, 0.f, 0.f, 0.15f },
		{ TEXT("sigil"), TEXT("hide"), TEXT("Sigil Brands"), TEXT("sigil:30,ecto:10"), TEXT("+6% damage, +6% health"), 0.06f, 0.f, 0.f, 0.06f },
		{ TEXT("mantle"), TEXT("hide"), TEXT("Pelt Mantle"), TEXT("pelt:35,hide:20"), TEXT("+10% health, +5% armour"), 0.f, 0.f, 0.05f, 0.1f },
		{ TEXT("boar"), TEXT("head"), TEXT("Boar Head"), TEXT("tusk:35,hide:20"), TEXT("+6% damage, +8% health"), 0.06f, 0.f, 0.f, 0.08f },
		{ TEXT("croc"), TEXT("head"), TEXT("Crocodile Head"), TEXT("hide:35,bone:20"), TEXT("+9% damage, +5% armour"), 0.09f, 0.f, 0.05f, 0.f },
		{ TEXT("twins"), TEXT("head"), TEXT("Twin Heads"), TEXT("bone:30,ecto:15"), TEXT("+5% damage, speed and health"), 0.05f, 0.05f, 0.f, 0.05f },
		{ TEXT("pincers"), TEXT("arms"), TEXT("Crab Pincers"), TEXT("tusk:25,gel:15"), TEXT("+9% damage, +7% armour"), 0.09f, 0.f, 0.07f, 0.f },
		{ TEXT("hammers"), TEXT("arms"), TEXT("Iron Hammers"), TEXT("iron:40,bone:10"), TEXT("+16% damage"), 0.16f, 0.f, 0.f, 0.f },
		{ TEXT("tentacles"), TEXT("back"), TEXT("Deep Tentacles"), TEXT("gel:35,ecto:15"), TEXT("+8% health, +6% damage"), 0.06f, 0.f, 0.f, 0.08f },
		{ TEXT("tanks"), TEXT("back"), TEXT("Alchemist's Tanks"), TEXT("iron:25,gel:25"), TEXT("mends 0.6% health a second, +5% health"), 0.f, 0.f, 0.f, 0.05f, 0.006f },
		{ TEXT("tomb"), TEXT("back"), TEXT("Chained Headstone"), TEXT("rune:25,iron:25"), TEXT("+10% armour, +5% health"), 0.f, 0.f, 0.1f, 0.05f },
		{ TEXT("ooze"), TEXT("hide"), TEXT("Ooze Skin"), TEXT("gel:40"), TEXT("mends 1% health a second"), 0.f, 0.f, 0.f, 0.f, 0.01f },
		{ TEXT("scales"), TEXT("hide"), TEXT("Drake Scales"), TEXT("hide:40,tusk:15"), TEXT("+10% armour, +5% health"), 0.f, 0.f, 0.1f, 0.05f },
		{ TEXT("plates"), TEXT("hide"), TEXT("Riveted Iron"), TEXT("iron:45"), TEXT("+14% armour"), 0.f, 0.f, 0.14f, 0.f },
		{ TEXT("fungus"), TEXT("hide"), TEXT("Fungal Bloom"), TEXT("gel:25,silk:20"), TEXT("mends 0.6% health a second, +8% health"), 0.f, 0.f, 0.f, 0.08f, 0.006f },
		{ TEXT("hooves"), TEXT("legs"), TEXT("Goat Hooves"), TEXT("hide:30,tusk:10"), TEXT("+8% speed, +4% damage"), 0.04f, 0.08f, 0.f, 0.f },
		{ TEXT("paws"), TEXT("legs"), TEXT("Beast Legs"), TEXT("pelt:35,bone:10"), TEXT("+12% speed"), 0.f, 0.12f, 0.f, 0.f },
		{ TEXT("talons"), TEXT("legs"), TEXT("Raptor Talons"), TEXT("wing:25,tusk:15"), TEXT("+8% damage, +3% speed"), 0.08f, 0.03f, 0.f, 0.f } };
	return All;
}

FString UAshenGame::SewGraft(FName Key)
{
	const FGraft* Graft = Grafts().FindByPredicate([Key](const FGraft& Each) { return Key == Each.Key; });
	if (!Graft || Hero().HeroClass != TEXT("Necromancer"))
	{
		return TEXT("Only a Necromancer has an Abomination to sew it onto");
	}
	const int32 Gold = (40 + 4 * FMath::Max(Hero().Level, 1)) * 10;
	TArray<FString> Needs;
	FString(Graft->Needs).ParseIntoArray(Needs, TEXT(","));
	for (const FString& Need : Needs)
	{
		FString Part, Count;
		Need.Split(TEXT(":"), &Part, &Count);
		if (Have(FName(*Part)) < FCString::Atoi(*Count))
		{
			return FString::Printf(TEXT("Needs %s %s (%d)"), *Count, MaterialOf(FName(*Part))->Name, Have(FName(*Part)));
		}
	}
	if (Hero().Gold < Gold)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Gold);
	}
	Hero().Gold -= Gold;
	for (const FString& Need : Needs)
	{
		FString Part, Count;
		Need.Split(TEXT(":"), &Part, &Count);
		Gain(FName(*Part), -FCString::Atoi(*Count));
	}
	Hero().Grafts.Add(Graft->Place, Key);
	Save();
	return FString(TEXT("Sister Morrow ties off the last thread: ")) + Graft->Name;
}

FString UAshenGame::FeedPet(FName Food)
{
	struct FFood { const TCHAR* Key; const TCHAR* Name; int32 Price; int32 Gives; const TCHAR* Likes; };
	const FFood Foods[] = { { TEXT("kibble"), TEXT("Trail Kibble"), 40, 10, TEXT("") }, { TEXT("broth"), TEXT("Bone Broth"), 160, 40, TEXT("wolf") }, { TEXT("honey"), TEXT("Wild Honeycomb"), 160, 40, TEXT("bear") },
		{ TEXT("jerky"), TEXT("Hunter's Jerky"), 160, 40, TEXT("lynx") } };
	FAshenCharacter& Who = Hero();
	if (CompanionKind().IsNone())
	{
		return TEXT("You have no companion to feed");
	}
	for (const FFood& Each : Foods)
	{
		if (Food != Each.Key)
		{
			continue;
		}
		const int32 Price = FMath::RoundToInt(Each.Price * (1.f + Who.Level / 25.f));
		if (Who.Gold < Price)
		{
			return FString::Printf(TEXT("Costs %d Cinders"), Price);
		}
		if (Who.Bond >= 20)
		{
			return TEXT("Your companion is fully bonded");
		}
		Who.Gold -= Price;
		const bool bLoved = CompanionKind() == Each.Likes;
		Who.BondExperience += Each.Likes[0] == 0 || bLoved ? Each.Gives : 15;
		FString Said = bLoved ? FString(TEXT("Your companion loved the ")) + Each.Name : FString(TEXT("Your companion ate the ")) + Each.Name;
		while (Who.Bond < 20 && Who.BondExperience >= 60 + 20 * Who.Bond)
		{
			Who.BondExperience -= 60 + 20 * Who.Bond;
			++Who.Bond;
			Said += FString::Printf(TEXT("   Bond level %d!"), Who.Bond);
		}
		Save();
		return Said;
	}
	return FString();
}

FString UAshenGame::BuyPetGear(bool bCollar)
{
	int32& Now = bCollar ? Hero().Collar : Hero().Barding;
	const TArray<FPetGear>& Gear = PetGear(bCollar);
	if (!Gear.IsValidIndex(Now))
	{
		return TEXT("There is none better");
	}
	if (Hero().Level < Gear[Now].Level)
	{
		return FString::Printf(TEXT("Requires level %d"), Gear[Now].Level);
	}
	if (Hero().Gold < Gear[Now].Price)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Gear[Now].Price);
	}
	Hero().Gold -= Gear[Now].Price;
	++Now;
	Save();
	return FString(TEXT("Fitted: ")) + Gear[Now - 1].Name;
}

void UAshenGame::PetPower(float& Damage, float& Health, float& Speed)
{
	const FAshenCharacter& Who = Hero();
	const int32 Level_ = FMath::Max(Who.PetLevel, 1);
	const FName Kind = CompanionKind();
	Damage = (1.f + 0.045f * (Level_ - 1)) * (1.f + (0.03f + (Kind == TEXT("lynx") ? 0.02f : 0.f)) * Who.Bond) * (Who.Collar ? 1.f + PetGear(true)[FMath::Min(Who.Collar, 4) - 1].Damage : 1.f);
	Health = (1.f + 0.06f * (Level_ - 1)) * (1.f + 0.04f * Who.Bond) * (Who.Barding ? 1.f + PetGear(false)[FMath::Min(Who.Barding, 4) - 1].Health : 1.f);
	Speed = 1.f + (Kind == TEXT("wolf") ? 0.015f * Who.Bond : 0.f);
	if (Kind == TEXT("abom"))
	{
		for (const TPair<FName, FName>& Sewn : Who.Grafts)
		{
			if (const FGraft* Graft = Grafts().FindByPredicate([&Sewn](const FGraft& Each) { return Sewn.Value == Each.Key; }))
			{
				Damage *= 1.f + Graft->Damage;
				Health *= (1.f + Graft->Health) * (1.f + Graft->Armor);
				Speed *= 1.f + Graft->Speed;
			}
		}
	}
	else
	{
		// What the manuals taught it.
		Damage *= 1.f + 0.05f * TaughtOf(Kind, TEXT("dm"));
		Health *= (1.f + 0.06f * TaughtOf(Kind, TEXT("hp"))) * (1.f + 0.02f * TaughtOf(Kind, TEXT("ar")));
	}
	Damage *= 1.f + Totals().Followers / 100.f;
}

float UAshenGame::PetMend()
{
	float Mend = 0.f;
	for (const TPair<FName, FName>& Sewn : Hero().Grafts)
	{
		const FGraft* Graft = CompanionKind() == TEXT("abom") ? Grafts().FindByPredicate([&Sewn](const FGraft& Each) { return Sewn.Value == Each.Key; }) : nullptr;
		Mend += Graft ? Graft->Mend : 0.f;
	}
	return Mend;
}

FString UAshenGame::TryTrades(int32 Floor)
{
#if UE_BUILD_SHIPPING
	return FString();
#else
	FAshenCharacter& Who = Hero();
	Who.Gold = 1000000;
	Who.DeepestFloor = Floor;
	Who.Level = FMath::Max(Who.Level, Floor * 2);
	for (const FAshenMaterial& Each : Materials())
	{
		Who.Materials.Add(Each.Key, 400);
	}
	FString Out;
	auto Say = [&Out](const FString& What, const FString& Came) { Out += What + TEXT(": ") + Came + TEXT("\n"); };
	Who.Bag.Reset();
	for (const TCHAR* Each : { TEXT("Weapon"), TEXT("Offhand"), TEXT("Helm"), TEXT("Armor"), TEXT("Cape"), TEXT("Ring") })
	{
		const TArray<FString> Shapes = PatternsFor(Each);
		if (Shapes.Num())
		{
			LayOut(Each, Shapes.Last());
			LearnPattern(Each, Shapes.Last());
			Bench.Infusion = TEXT("tusk");
			const FString Came = Forge();
			Say(FString(TEXT("forge ")) + Each, Came + TEXT(" | ") + (Who.Bag.Num() ? Numbers(Who.Bag.Last()) : FString()));
		}
	}
	for (int32 Time = 0; Time < 9; ++Time)
	{
		const FString Came = Enhance(0, false);
		if (Time == 0 || Time == 3 || Time == 8)
		{
			Say(TEXT("enhance"), Came);
		}
	}
	for (const FName& Element : Elements())
	{
		const FString Grew = GrowCrystal(Element, TEXT("ruby"));
		const FString Put_ = SetCrystal(FName(*(Element.ToString() + TEXT(":3"))), 0, false);
		Say(TEXT("crystal"), Grew + TEXT(" | ") + Put_ + TEXT(" | ") + Numbers(Who.Bag[0]));
	}
	GrowCrystal(TEXT("Fire"), TEXT("diamond"));
	const FString Dragon = Dragonforge(TEXT("Armor"), 0, TEXT("Fire:5"));
	Say(TEXT("dragonforge"), Dragon + TEXT(" | ") + Numbers(Who.Bag.Last()));
	const int32 Put = EquipBest();
	Say(TEXT("equipped"), FString::FromInt(Put));
	Say(TEXT("enchant"), EnchantWeapon(TEXT("Ice")));
	for (int32 Quality = 0; Quality < 3; ++Quality)
	{
		Say(TEXT("brew"), Brew(false, Quality) + TEXT(" | ") + Brew(true, Quality));
	}
	Say(TEXT("tools"), BetterTool(0) + TEXT(" | ") + BetterTool(1) + TEXT(" | ") + BetterTool(2));
	Say(TEXT("scabbard"), MakeSheath(TEXT("drakehide"), TEXT("gold"), 3));
	for (int32 Time = 0; Time < 300; ++Time)
	{
		Wear(true);
	}
	const FString Broken = FString::Printf(TEXT("broken %d, mending %d Cinders, "), WornIn(TEXT("Weapon")) && WornIn(TEXT("Weapon"))->IsBroken() ? 1 : 0, RepairCost());
	Say(TEXT("worn out"), Broken + RepairAll());
	Say(TEXT("box"), OpenCache(2));
	Say(TEXT("dice"), Dice(10));
	Say(TEXT("table"), Dine() + TEXT(" | ") + BuyPouch());
	Who.Standing = 2100;
	PostQuests();
	for (const FAshenQuest& Quest : Who.Board)
	{
		Say(TEXT("notice"), FString::Printf(TEXT("%d* %s | %s | %d Cinders %d xp"), Quest.Stars, *Quest.Title, *Quest.Goal, Quest.Gold, Quest.Experience));
	}
	while (Who.Board.Num() && Who.Quests.Num() < QuestPlaces())
	{
		AcceptQuest(0);
	}
	for (FAshenQuest& Quest : Who.Quests)
	{
		Quest.Done = Quest.Need;
	}
	for (int32 Index = Who.Quests.Num() - 1; Index >= 0; --Index)
	{
		const FString Came = HandIn(Index);
		Say(TEXT("hand in"), Came.IsEmpty() ? TEXT("not done: ") + Who.Quests[Index].Title : Came);
	}
	for (int32 Time = 0; Time < 4; ++Time)
	{
		const FAshenItem Piece = MakeSetPiece(Floor);
		Say(TEXT("set piece"), Piece.Name + TEXT(" / ") + Piece.Base + TEXT(" / ") + Piece.Slot.ToString() + TEXT(" / ") + Numbers(Piece) + TEXT(" / ") + FString::Join(SetLines(Piece.Set), TEXT("; ")));
	}
	for (int32 Time = 0; Time < 5; ++Time)
	{
		Say(TEXT("drop"), MakeItem(Floor, Time > 2).Describe());
	}
	Who.Slain.Add(TEXT("goblin"), 60);
	Say(TEXT("bounty"), ClaimBounty(TEXT("goblin")));
	Say(TEXT("store"), BuyWare(TEXT("m_ember"), 1));
	Say(TEXT("reward"), Reward(Floor, true, NAME_None, TEXT("goblin"), false));
	float Damage, Health, Speed;
	PetPower(Damage, Health, Speed);
	const FAshenTotals Sum = Totals();
	Say(TEXT("totals"), FString::Printf(TEXT("health %.0f of base %.0f, mana %.0f, damage %.0f%%, armor %.0f, crit %.0f, speed %.0f, cooldown %.0f, pet %.2f"), Sum.Health, BaseHealth(), Sum.Mana, Sum.Damage, Sum.Armor, Sum.Crit, Sum.Speed, Sum.CooldownCut, Damage));
	return Out;
#endif
}

// ---- the Guild Shop

void UAshenGame::StockGuild()
{
	const int32 Now = GuildRank();
	if (GuildGearRank == Now)
	{
		return;
	}
	GuildGearRank = Now;
	GuildGear.Reset();
	const int32 Counts[] = { 4, 5, 6, 7, 8, 8 }, Least[] = { 0, 1, 1, 2, 2, 2 };
	const TCHAR* Slots[] = { TEXT("Weapon"), TEXT("Armor"), TEXT("Helm"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet"), TEXT("Offhand"), TEXT("Ring"), TEXT("Amulet"), TEXT("Cape") };
	const int32 Of = FMath::Clamp(Now, 0, 5);
	for (int32 Index = 0; Index < Counts[Of]; ++Index)
	{
		const FName Want(Slots[(Index * 3 + Now) % UE_ARRAY_COUNT(Slots)]);
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const float Roll = FMath::FRand();
			const FAshenItem Item = MakeItem(Hero().DeepestFloor, false, true, FMath::Max(Least[Of], Roll < 0.08f ? 2 : Roll < 0.4f ? 1 : 0));
			if (Item.Slot == Want)
			{
				GuildGear.Add(Item);
				break;
			}
		}
	}
}

int32 UAshenGame::GuildPrice(const FAshenItem& Item)
{
	return FMath::Max(20, FMath::RoundToInt(Item.Price * (1.f - 0.04f * GuildRank()) / 5.f) * 5);
}

bool UAshenGame::BuyGuildGear(int32 Index)
{
	FAshenCharacter& Who = Hero();
	if (!GuildGear.IsValidIndex(Index) || Who.Gold < GuildPrice(GuildGear[Index]) || Who.Bag.Num() >= BagSpace())
	{
		return false;
	}
	Who.Gold -= GuildPrice(GuildGear[Index]);
	Who.Bag.Add(GuildGear[Index]);
	GuildGear.RemoveAt(Index);
	Save();
	return true;
}

TArray<FName> UAshenGame::GuildSupplies()
{
	static const TCHAR* Lists[] = { TEXT("hp,mp"), TEXT("hp,mp,hp2,mp2,rs"), TEXT("hp2,mp2,hp3,mp3,rs,ar"), TEXT("hp2,mp2,hp3,mp3,rs,ar,fu,rg"), TEXT("hp3,mp3,rs,ar,fu,rg,sp,fe"), TEXT("hp3,mp3,rs,ar,fu,rg,sp,fe") };
	TArray<FString> Keys;
	FString(Lists[FMath::Clamp(GuildRank(), 0, 5)]).ParseIntoArray(Keys, TEXT(","));
	TArray<FName> Out;
	for (const FString& Each : Keys)
	{
		Out.Add(FName(*Each));
	}
	return Out;
}
