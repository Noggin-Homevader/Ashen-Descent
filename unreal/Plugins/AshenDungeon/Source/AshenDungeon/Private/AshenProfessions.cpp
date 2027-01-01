#include "AshenSave.h"
#include "AshenStyle.h"

// The five trades of the hands, with Ashen Descent's own fish and dishes: what is caught, cooked and refined, and what practice brings.

const TArray<FAshenFish>& UAshenGame::FishKinds()
{
	static const TArray<FAshenFish> All = { { TEXT("bream"), TEXT("Ash Bream"), 0, 5, 18, 38, 0xB0A890 }, { TEXT("eel"), TEXT("Lantern Eel"), 0, 6, 40, 85, 0x6A7A4A }, { TEXT("perch"), TEXT("Cinder Perch"), 0, 5, 14, 32, 0xC86A3A }, { TEXT("herring"), TEXT("Grey Herring"), 0, 4, 16, 30, 0x9AB0BC },
		{ TEXT("pike"), TEXT("Mire Pike"), 1, 13, 55, 110, 0x6A8A4A }, { TEXT("ray"), TEXT("Slate Ray"), 1, 15, 45, 95, 0x5A6478 }, { TEXT("crab"), TEXT("Quay Crab"), 1, 12, 10, 24, 0xB04A3A }, { TEXT("salmon"), TEXT("Frostfin Salmon"), 2, 32, 60, 120, 0x8AC8E8 }, { TEXT("angler"), TEXT("Deep Angler"), 2, 36, 35, 80, 0x4A3A6A },
		{ TEXT("sturgeon"), TEXT("King Sturgeon"), 3, 95, 140, 290, 0x8A94A4 }, { TEXT("drake"), TEXT("Tide Drake"), 3, 130, 90, 210, 0x3AA0A8 } };
	return All;
}

const TArray<FAshenPantry>& UAshenGame::PantryKinds()
{
	static const TArray<FAshenPantry> All = { { TEXT("flour"), TEXT("Millstone Flour"), 6, TEXT("bread") }, { TEXT("honey"), TEXT("Heather Honey"), 10, TEXT("bread") }, { TEXT("cheese"), TEXT("Winter Cheese"), 9, TEXT("cheese") }, { TEXT("butter"), TEXT("Brown Butter"), 7, TEXT("cheese") },
		{ TEXT("apple"), TEXT("Cinder Apples"), 5, TEXT("fruit") }, { TEXT("roots"), TEXT("Hearth Roots"), 5, TEXT("fruit") }, { TEXT("spice"), TEXT("Red Spice"), 14, TEXT("spice") }, { TEXT("salt"), TEXT("Sea Salt"), 6, TEXT("spice") } };
	return All;
}

const TArray<FAshenDish>& UAshenGame::Dishes()
{
	static const TArray<FAshenDish> All = {
		{ TEXT("loaf"), TEXT("Traveller's Loaf"), { { TEXT("flour"), 2 }, { TEXT("salt"), 1 } }, 3, { { TEXT("str"), 6 } }, 1 }, { TEXT("cake"), TEXT("Spiced Apple Cake"), { { TEXT("flour"), 1 }, { TEXT("apple"), 2 }, { TEXT("spice"), 1 } }, 4, { { TEXT("ene"), 8 }, { TEXT("cdr"), 4 } }, 2 },
		{ TEXT("tart"), TEXT("Winter Cheese Tart"), { { TEXT("flour"), 1 }, { TEXT("cheese"), 2 } }, 4, { { TEXT("vit"), 6 }, { TEXT("arm"), 6 } }, 2 }, { TEXT("pot"), TEXT("Hearth Pottage"), { { TEXT("roots"), 2 }, { TEXT("butter"), 1 }, { TEXT("salt"), 1 } }, 4, { { TEXT("vit"), 8 } }, 1 },
		{ TEXT("bream"), TEXT("Pan-Fried Bream"), { { TEXT("bream"), 2 } }, 3, { { TEXT("vit"), 6 } }, 1 }, { TEXT("eel"), TEXT("Smoked Lantern Eel"), { { TEXT("eel"), 2 } }, 3, { { TEXT("ene"), 8 } }, 1 }, { TEXT("perch"), TEXT("Perch Skewers"), { { TEXT("perch"), 2 } }, 3, { { TEXT("dex"), 8 } }, 1 },
		{ TEXT("herring"), TEXT("Salt Herring"), { { TEXT("herring"), 3 } }, 3, { { TEXT("str"), 8 } }, 1 }, { TEXT("pike"), TEXT("Pike in Brown Butter"), { { TEXT("pike"), 1 }, { TEXT("butter"), 1 } }, 4, { { TEXT("dmg"), 8 } }, 3 }, { TEXT("crab"), TEXT("Quay Crab Broth"), { { TEXT("crab"), 2 } }, 4, { { TEXT("arm"), 12 } }, 3 },
		{ TEXT("ray"), TEXT("Seared Ray Wing"), { { TEXT("ray"), 1 } }, 4, { { TEXT("spd"), 6 } }, 3 }, { TEXT("salmon"), TEXT("Salmon on Cedar"), { { TEXT("salmon"), 1 } }, 5, { { TEXT("crt"), 6 } }, 5 }, { TEXT("angler"), TEXT("Angler's Stew"), { { TEXT("angler"), 1 }, { TEXT("eel"), 1 }, { TEXT("spice"), 1 } }, 5, { { TEXT("cdr"), 8 } }, 5 },
		{ TEXT("sturgeon"), TEXT("Sturgeon Feast"), { { TEXT("sturgeon"), 1 }, { TEXT("honey"), 1 } }, 6, { { TEXT("str"), 8 }, { TEXT("dex"), 8 }, { TEXT("vit"), 8 }, { TEXT("ene"), 8 } }, 8 }, { TEXT("drake"), TEXT("Tide Drake Steak"), { { TEXT("drake"), 1 }, { TEXT("spice"), 1 } }, 8, { { TEXT("dmg"), 12 }, { TEXT("crt"), 6 } }, 8 } };
	return All;
}

const TArray<FAshenTradeOfHands>& UAshenGame::Trades()
{
	static const TArray<FAshenTradeOfHands> All = { { TEXT("Logging"), TEXT("Fell timber"), TEXT("Trees in the woods and the Wilds, fallen beams in the halls, and the woodlot in the artisans' court."), 0xB07A3A }, { TEXT("Mining"), TEXT("Break ore"), TEXT("Veins along the dungeon's walls, and the rock face in the court."), 0x9AA8BC },
		{ TEXT("Herbalism"), TEXT("Gather herbs"), TEXT("Flowers on every floor, and the beds in the court."), 0x7ACB6A }, { TEXT("Fishing"), TEXT("Cast a line"), TEXT("Any water will do. Where the water is seen to stir, the rare ones are feeding."), 0x4AA8E0 }, { TEXT("Cooking"), TEXT("Cook a dish"), TEXT("At a town fire: Hob's hearth in the tavern, or the kitchen in the court."), 0xF08A3A } };
	return All;
}

int32 UAshenGame::TradeLevel(FName Trade)
{
	return FMath::Min(20, 1 + FMath::FloorToInt(FMath::Sqrt(Hero().TradeSkill.FindRef(Trade) / 9.f)));
}

float UAshenGame::TradeProgress(FName Trade)
{
	const int32 Level = TradeLevel(Trade);
	const float Low = 9.f * (Level - 1) * (Level - 1), High = 9.f * Level * Level;
	return Level >= 20 ? 1.f : FMath::Clamp((Hero().TradeSkill.FindRef(Trade) - Low) / (High - Low), 0.f, 1.f);
}

FString UAshenGame::Practise(FName Trade, int32 Much)
{
	const int32 Before = TradeLevel(Trade);
	Hero().TradeSkill.FindOrAdd(Trade) += Much;
	const int32 Now = TradeLevel(Trade);
	return Now > Before ? FString::Printf(TEXT("   %s is now level %d"), *Trade.ToString(), Now) : FString();
}

int32 UAshenGame::Larder(FName Key)
{
	return Hero().Larder.FindRef(Key);
}

FString UAshenGame::LarderName(FName Key)
{
	for (const FAshenFish& Each : FishKinds()) { if (Key == Each.Key) { return Each.Name; } }
	for (const FAshenPantry& Each : PantryKinds()) { if (Key == Each.Key) { return Each.Name; } }
	return Key.ToString();
}

FName UAshenGame::Bite(bool bRich)
{
	// Ashen Descent's odds; practice and a stirring water better them.
	const float Luck = FMath::Min(.10f, Hero().Fished * .0006f) + .004f * (TradeLevel(TEXT("Fishing")) - 1) + (Hero().Bait > 0 ? .04f : 0.f), Roll = FMath::FRand();
	const float Top = bRich ? .09f : .03f, Rare = bRich ? .32f : .15f, Some = bRich ? .68f : .42f;
	const int32 Rank = Roll < Top + Luck * .4f ? 3 : Roll < Rare + Luck ? 2 : Roll < Some + Luck ? 1 : 0;
	Hero().Bait = FMath::Max(0, Hero().Bait - 1);
	TArray<FName> Fits;
	for (const FAshenFish& Each : FishKinds())
	{
		if (Each.Rank == Rank)
		{
			Fits.Add(Each.Key);
		}
	}
	return Fits[FMath::RandHelper(Fits.Num())];
}

FString UAshenGame::Land(FName Key)
{
	const FAshenFish* Fish = FishKinds().FindByPredicate([Key](const FAshenFish& Each) { return Key == Each.Key; });
	if (!Fish)
	{
		return FString();
	}
	FAshenCharacter& Who = Hero();
	const int32 Long = FMath::RoundToInt(Fish->Least + (Fish->Most - Fish->Least) * FMath::Pow(FMath::FRand(), 1.6f));
	++Who.Larder.FindOrAdd(Key);
	++Who.Fished;
	int32& Best = Who.FishBest.FindOrAdd(Key);
	const bool bNew = Long > Best;
	Best = FMath::Max(Best, Long);
	const FString Grew = Practise(TEXT("Fishing"), 3 + 4 * Fish->Rank);
	Save();
	static const TCHAR* Ranks[] = { TEXT(""), TEXT("Uncommon: "), TEXT("Rare: "), TEXT("Wondrous: ") };
	return FString::Printf(TEXT("%s%s, %d cm%s%s"), Ranks[Fish->Rank], Fish->Name, Long, bNew ? TEXT(". Your best yet.") : TEXT("."), *Grew);
}

int32 UAshenGame::FishPrice(FName Key)
{
	const FAshenFish* Fish = FishKinds().FindByPredicate([Key](const FAshenFish& Each) { return Key == Each.Key; });
	return Fish ? FMath::RoundToInt(Fish->Value * (1.f + Hero().Level * .14f)) : 0;
}

FString UAshenGame::SellFish(FName Key)
{
	int32 Count = 0, Gold = 0;
	for (const FAshenFish& Each : FishKinds())
	{
		int32& Have_ = Hero().Larder.FindOrAdd(Each.Key);
		const int32 Take = Key.IsNone() ? Have_ : Key == Each.Key ? FMath::Min(Have_, 1) : 0;
		Have_ -= Take;
		Count += Take;
		Gold += Take * FishPrice(Each.Key);
	}
	if (!Count)
	{
		return TEXT("\"Bring me something wet.\"");
	}
	Hero().Gold += Gold;
	Save();
	return FString::Printf(TEXT("Sold %d fish for %d Cinders"), Count, Gold);
}

int32 UAshenGame::PantryPrice(FName Key)
{
	const FAshenPantry* Thing = PantryKinds().FindByPredicate([Key](const FAshenPantry& Each) { return Key == Each.Key; });
	return Key == TEXT("bait") ? FMath::RoundToInt(20 * (1.f + Hero().Level * .06f)) : Thing ? FMath::RoundToInt(Thing->Price * (1.f + Hero().Level * .06f)) : 0;
}

FString UAshenGame::BuyPantry(FName Key)
{
	const int32 Price = PantryPrice(Key);
	if (Hero().Gold < Price)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Price);
	}
	Hero().Gold -= Price;
	if (Key == TEXT("bait"))
	{
		Hero().Bait += 5;
		Save();
		return TEXT("Glow-worm bait, for your next five bites");
	}
	++Hero().Larder.FindOrAdd(Key);
	Save();
	return LarderName(Key) + TEXT(", for the pot");
}

FString UAshenGame::DishSays(const FAshenDish& Dish)
{
	static const TMap<FName, const TCHAR*> Names = { { TEXT("vit"), TEXT("+%.0f Vitality") }, { TEXT("ene"), TEXT("+%.0f Energy") }, { TEXT("dex"), TEXT("+%.0f Dexterity") }, { TEXT("str"), TEXT("+%.0f Strength") }, { TEXT("dmg"), TEXT("+%.0f%% damage") }, { TEXT("arm"), TEXT("+%.0f armour") },
		{ TEXT("spd"), TEXT("+%.0f%% speed") }, { TEXT("crt"), TEXT("+%.0f%% critical") }, { TEXT("cdr"), TEXT("+%.0f%% quicker skills") } };
	FString Out;
	for (const TPair<FName, float>& Each : Dish.Gives)
	{
		if (const TCHAR* const* Name = Names.Find(Each.Key))
		{
			Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(*Name).Replace(TEXT("%.0f"), *FString::FromInt(FMath::RoundToInt(Each.Value))).Replace(TEXT("%%"), TEXT("%"));
		}
	}
	return Out;
}

FString UAshenGame::CookTrouble(const FAshenDish& Dish)
{
	if (TradeLevel(TEXT("Cooking")) < Dish.Skill)
	{
		return FString::Printf(TEXT("Needs Cooking %d"), Dish.Skill);
	}
	for (const TPair<FName, int32>& Each : Dish.Needs)
	{
		if (Larder(Each.Key) < Each.Value)
		{
			return FString::Printf(TEXT("Needs %d %s (%d)"), Each.Value, *LarderName(Each.Key), Larder(Each.Key));
		}
	}
	return FString();
}

FString UAshenGame::Cook(FName Key)
{
	const FAshenDish* Dish = Dishes().FindByPredicate([Key](const FAshenDish& Each) { return Key == Each.Key; });
	const FString Trouble = Dish ? CookTrouble(*Dish) : TEXT("No such dish");
	if (!Trouble.IsEmpty())
	{
		return Trouble;
	}
	for (const TPair<FName, int32>& Each : Dish->Needs)
	{
		Hero().Larder.FindOrAdd(Each.Key) -= Each.Value;
	}
	// A practised hand makes it last.
	Hero().Dish = Key;
	Hero().DishFloors = Dish->Floors + TradeLevel(TEXT("Cooking")) / 5;
	const FString Grew = Practise(TEXT("Cooking"), 4 + 2 * Dish->Skill);
	Used.Add(TEXT("rest"));
	Save();
	return FString::Printf(TEXT("%s: %s for %d floors.%s"), Dish->Name, *DishSays(*Dish), Hero().DishFloors, *Grew);
}

float UAshenGame::DishGives(FName What)
{
	if (Hero().DishFloors <= 0)
	{
		return 0.f;
	}
	const FName Key = Hero().Dish;
	const FAshenDish* Dish = Dishes().FindByPredicate([Key](const FAshenDish& Each) { return Key == Each.Key; });
	const float* Found = Dish ? Dish->Gives.Find(What) : nullptr;
	return Found ? *Found : 0.f;
}

FString UAshenGame::RefineTrouble(FName Key)
{
	const FAshenMaterial* From = MaterialOf(Key);
	if (!From || From->Tier() >= 5)
	{
		return TEXT("It cannot be bettered");
	}
	const FString Sort = From->Sort();
	const FName Trade = Sort == TEXT("wood") ? TEXT("Logging") : Sort == TEXT("metal") ? TEXT("Mining") : TEXT("Herbalism");
	const int32 Skill = From->Tier() * 3;
	return TradeLevel(Trade) < Skill ? FString::Printf(TEXT("Needs %s %d"), *AshenStyle::Said(Trade), Skill) : Have(Key) < 4 ? FString::Printf(TEXT("Needs 4 (%d)"), Have(Key)) : Hero().Gold < RefinePrice(Key) ? FString::Printf(TEXT("Costs %d Cinders"), RefinePrice(Key)) : FString();
}

int32 UAshenGame::RefinePrice(FName Key)
{
	const FAshenMaterial* From = MaterialOf(Key);
	return From ? 12 * From->Tier() * From->Tier() : 0;
}

FString UAshenGame::Refine(FName Key)
{
	const FString Trouble = RefineTrouble(Key);
	const FAshenMaterial* From = MaterialOf(Key);
	if (!Trouble.IsEmpty() || !From)
	{
		return Trouble;
	}
	TArray<const FAshenMaterial*> Fits;
	for (const FAshenMaterial& Each : Materials())
	{
		if (Each.Sort() == From->Sort() && Each.Tier() == From->Tier() + 1)
		{
			Fits.Add(&Each);
		}
	}
	if (Fits.IsEmpty())
	{
		return TEXT("It cannot be bettered");
	}
	Hero().Gold -= RefinePrice(Key);
	Gain(Key, -4);
	const FAshenMaterial* Made = Fits[FMath::RandHelper(Fits.Num())];
	const FName Trade = From->Sort() == TEXT("wood") ? TEXT("Logging") : From->Sort() == TEXT("metal") ? TEXT("Mining") : TEXT("Herbalism");
	const int32 Count = 1 + (FMath::FRand() < .03f * TradeLevel(Trade) ? 1 : 0);
	Gain(Made->Key, Count);
	const FString Grew = Practise(Trade, 3 * From->Tier());
	Save();
	return FString::Printf(TEXT("+%d %s%s"), Count, Made->Name, *Grew);
}

int32 UAshenGame::StuffPrice(FName Key)
{
	// What the Trading Post gives for a monster's part, by Ashen Descent's own list.
	static const TMap<FName, int32> Prices = { { TEXT("core"), 60 }, { TEXT("ess"), 90 }, { TEXT("dsc"), 45 } };
	static const TMap<FString, int32> Plain_ = { { TEXT("hide"), 3 }, { TEXT("pelt"), 3 }, { TEXT("wing"), 3 }, { TEXT("silk"), 4 }, { TEXT("gel"), 3 }, { TEXT("bone"), 3 }, { TEXT("tusk"), 4 }, { TEXT("ecto"), 5 }, { TEXT("sigil"), 6 }, { TEXT("rune"), 7 }, { TEXT("iron"), 4 } };
	if (const int32* Found = Prices.Find(Key))
	{
		return *Found;
	}
	const FAshenMaterial* Material = MaterialOf(Key);
	if (!Material || Material->Sort() != TEXT("part"))
	{
		return 0;
	}
	FString Root = Key.ToString();
	const int32 Tier = Root.EndsWith(TEXT("3")) ? 3 : Root.EndsWith(TEXT("2")) ? 2 : 1;
	Root = Tier > 1 ? Root.LeftChop(1) : Root;
	const int32 One = Plain_.FindRef(Root);
	return Tier == 1 ? One : FMath::RoundToInt(One * (Tier == 2 ? 2.6f : 7.f));
}

FString UAshenGame::SellStuff(FName Key, int32 Count)
{
	const int32 Have_ = Have(Key), Many = Count <= 0 ? Have_ : FMath::Min(Count, Have_), Price = StuffPrice(Key);
	if (Many <= 0 || Price <= 0)
	{
		return TEXT("Nothing to sell");
	}
	Gain(Key, -Many);
	Hero().Gold += Many * Price;
	Save();
	return FString::Printf(TEXT("Sold %d %s for %d Cinders"), Many, MaterialOf(Key)->Name, Many * Price);
}
