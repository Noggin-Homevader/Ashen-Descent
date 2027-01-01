#include "AshenSave.h"

#include "AshenRaid.h"

// What the raids pay, by Ashen Descent's rules: marks, relics and regalia.

namespace
{
	enum { Damage, Health, Mana, Armor, Crit, Speed };

	struct FArm { const TCHAR* Raid; const TCHAR* Id; const TCHAR* Name; const TCHAR* Base; TArray<int32> Better; const TCHAR* About; };
	const TArray<FArm>& Arms()
	{
		static const TArray<FArm> All = {
			{ TEXT("skarn"), TEXT("rwmaul"), TEXT("Cairnbreaker"), TEXT("War Maul"), { Damage, Damage, Health }, TEXT("A boundary stone on a thorn trunk. It still remembers which side is yours.") },
			{ TEXT("skarn"), TEXT("rwfist"), TEXT("Hill-King's Fist"), TEXT("Warhammer"), { Damage, Health, Armor }, TEXT("The hand of the king they buried in the hill. It closes when you let go.") },
			{ TEXT("skarn"), TEXT("rwbeacon"), TEXT("The Last Watch"), TEXT("Halberd"), { Damage, Crit, Health }, TEXT("The tower keeper never put out his lamp. Neither will you.") },
			{ TEXT("skarn"), TEXT("rwgate"), TEXT("Barrowgate"), TEXT("Tower Shield"), { Armor }, TEXT("The door of a grave mound. It was made to keep something in.") },
			{ TEXT("ash"), TEXT("r2lance"), TEXT("Noon"), TEXT("Spear"), { Damage, Crit, Crit }, TEXT("The barb of its first sting, shed and hafted. At midday it casts no shadow. At midnight it casts one anyway.") },
			{ TEXT("ash"), TEXT("r2fang"), TEXT("Widow of Kings"), TEXT("Dagger"), { Damage, Crit, Speed }, TEXT("Cut from the small claw it used for eating priests. The line in the blade is still warm.") },
			{ TEXT("ash"), TEXT("r2bow"), TEXT("Horizon"), TEXT("Longbow"), { Damage, Crit, Speed }, TEXT("Two of its legs, strung with its own gut. It draws the way a dune does: slowly, then all at once.") },
			{ TEXT("ash"), TEXT("r2disc"), TEXT("Dusk Falls"), TEXT("Round Shield"), { Armor }, TEXT("The sun from above the temple door. It broke when the real one went out.") },
			{ TEXT("vhool"), TEXT("r3lure"), TEXT("The Lure"), TEXT("Staff"), { Damage, Mana, Mana }, TEXT("Her own lamp, cut off with a boat hook. Things still swim toward it.") },
			{ TEXT("vhool"), TEXT("r3reap"), TEXT("Reaping Tide"), TEXT("Scythe"), { Damage, Crit, Health }, TEXT("A rib of hers, ground to an edge by the current.") },
			{ TEXT("vhool"), TEXT("r3caul"), TEXT("Firstborn"), TEXT("Wand"), { Damage, Mana, Crit }, TEXT("The one that hatched early, asleep on a finger bone. Do not wake it.") },
			{ TEXT("hrim"), TEXT("r4tooth"), TEXT("Winter's Tooth"), TEXT("Longsword"), { Damage, Crit, Health }, TEXT("One of her milk teeth. The hilt is horn, and it is never warm.") },
			{ TEXT("hrim"), TEXT("r4cleave"), TEXT("Rimecleaver"), TEXT("War Axe"), { Damage, Damage, Health }, TEXT("Frost still grows on the edge. It has to be knocked off each morning.") },
			{ TEXT("hrim"), TEXT("r4maw"), TEXT("The Long Night"), TEXT("Greataxe"), { Damage, Crit, Damage }, TEXT("Jaw and glacier on a black haft. The last thing a kingdom saw.") } };
		return All;
	}

	const TCHAR* Places[] = { TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet"), TEXT("Cape"), TEXT("Amulet"), TEXT("Ring") };
}

TArray<FAshenRelic> UAshenGame::RelicsOf(FName Raid)
{
	TArray<FAshenRelic> Found;
	for (const FArm& Each : Arms())
	{
		if (Raid == Each.Raid)
		{
			const FString Base(Each.Base);
			Found.Add({ Each.Id, Base.Contains(TEXT("Shield")) ? TEXT("Offhand") : TEXT("Weapon"), Each.Name, Base, Each.Better, Each.About });
		}
	}
	for (const TCHAR* Place : Places)
	{
		// A piece of regalia: its set and its place.
		Found.Add({ FName(*FString::Printf(TEXT("R_%s:%s"), *Raid.ToString(), Place)), Place, FString(), FString(), {}, FString() });
	}
	return Found;
}

FAshenItem UAshenGame::MakeRelic(FName Id, int32 Floor)
{
	FString Set, Place;
	// Better than anything else to be found so deep.
	const int32 Deep = FMath::Max(Floor, 11) + 6;
	if (Id.ToString().Split(TEXT(":"), &Set, &Place))
	{
		FAshenItem Piece = MakePieceOf(FName(*Set), Place, Deep - 1);
		Piece.Relic = FName(*Set);
		return Piece;
	}
	const FArm* Arm = Arms().FindByPredicate([Id](const FArm& Each) { return Id == Each.Id; });
	if (!Arm)
	{
		return MakeItem(Floor, true, true);
	}
	const bool bShield = FString(Arm->Base).Contains(TEXT("Shield"));
	FAshenItem Item = MakePlain(Deep, 3, bShield ? TEXT("Offhand") : TEXT("Weapon"), Arm->Base, bShield ? FName(TEXT("Warrior")) : FName());
	Item.Name = Arm->Name;
	Item.Relic = Id;
	Item.Damage *= 1.12f;
	Item.Health *= bShield ? 1.25f : 1.f;
	Item.Armor *= bShield ? 1.25f : 1.f;
	const float Quality = 3.5f * (1.f + 0.15f * (Deep - 1)) * 0.6f;
	for (const int32 Stat : Arm->Better)
	{
		Hone(Item, Stat, Quality);
	}
	Item.Damage = FMath::RoundToFloat(Item.Damage);
	Item.Health = FMath::RoundToFloat(Item.Health);
	Item.Armor = FMath::RoundToFloat(Item.Armor);
	Item.Price = FMath::RoundToInt(Item.Price * 1.5f);
	return Item;
}

bool UAshenGame::RaidOpen(FName Raid)
{
	const FAshenRaidDef* Def = FAshenRaidDef::Of(Raid);
	return Def && (Hero().DeepestFloor > Def->Home || Hero().RaidWins.FindRef(Raid) > 0);
}

int32 UAshenGame::RaidTierWon(FName Raid)
{
	// Victories from before there were tiers were over the first.
	return FMath::Max(Hero().RaidTiers.FindRef(Raid), Hero().RaidWins.FindRef(Raid) > 0 ? 1 : 0);
}

int32 UAshenGame::RaidFloor(FName Raid)
{
	const FAshenRaidDef* Def = FAshenRaidDef::Of(Raid);
	return FMath::Max(Def ? Def->Home : 10, Hero().DeepestFloor / 10 * 10);
}

FString UAshenGame::GuardianSpoils(int32 Floor)
{
	FAshenCharacter& Who = Hero();
	const FName Mark(*FString::Printf(TEXT("guardian_%d"), Floor));
	const bool bFirst = !Who.Uniques.Contains(Mark);
	Who.Uniques.AddUnique(Mark);
	FString Said;
	auto Take = [&](const FAshenItem& Item)
	{
		// What does not fit in the bag goes to the stash.
		if (Who.Bag.Num() < BagSpace())
		{
			Note(Item);
			Who.Bag.Add(Item);
		}
		else
		{
			Data->Stash.Add(Item);
		}
		Said += TEXT("   ") + Item.Name;
	};
	const int32 Gold = (bFirst ? 3 : 1) * (150 + 26 * Floor);
	Who.Gold += Gold;
	Gain(TEXT("core"), 2);
	Take(MakeItem(Floor + 3, true, true, 2));
	if (FMath::FRand() < 0.35f)
	{
		Take(MakeItem(Floor + 4, true, true, 3));
	}
	if (bFirst)
	{
		Gain(TEXT("ess"), 4);
		Take(MakeItem(Floor + 4, true, true, 3));
		Take(MakeItem(Floor + 4, true, true, 2));
	}
	Save();
	return FString::Printf(TEXT("%s+%d Cinders, 2 Boss Cores and%s"), bFirst ? TEXT("FIRST VICTORY.  ") : TEXT(""), Gold, *Said);
}

FString UAshenGame::RaidSpoils(FName Raid, int32 Tier, int32 Floor)
{
	const bool bScout = Tier <= 0;
	const FAshenRaidDef* Def = FAshenRaidDef::Of(Raid);
	if (!Def)
	{
		return FString();
	}
	FAshenCharacter& Who = Hero();
	FString Said;
	auto Take = [&](const FAshenItem& Item)
	{
		// What does not fit in the bag goes to the stash rather than be lost on the field.
		if (Who.Bag.Num() < BagSpace())
		{
			Note(Item);
			Who.Bag.Add(Item);
		}
		else
		{
			Data->Stash.Add(Item);
		}
		Said += TEXT("   ") + Item.Name;
	};
	const int32 Gold = (bScout ? 1 : 3 + Tier) * (150 + 26 * Floor);
	Who.Gold += Gold;
	Gain(TEXT("core"), bScout ? 1 : 2 + Tier);
	Take(MakeItem(Floor + 3, true, true, 2));
	if (bScout)
	{
		Said = FString::Printf(TEXT("+%d Cinders, a Boss Core and%s. Fight it at full strength for its relics."), Gold, *Said);
	}
	else
	{
		// The first victory over each face counts as a first.
		const bool bFirst = RaidTierWon(Raid) < Tier;
		++Who.RaidWins.FindOrAdd(Raid);
		Who.RaidTiers.Add(Raid, FMath::Max(Who.RaidTiers.FindRef(Raid), Tier));
		Who.RaidMarks.FindOrAdd(Raid) += Tier;
		const int32 Dry = ++Who.RaidDry.FindOrAdd(Raid);
		Gain(TEXT("ess"), 3);
		Take(MakeItem(Floor + 4, true, true, 2));
		Take(MakeItem(Floor + 5, true, true, 3));
		// The first victory always gives a relic; after that one in three, and never four without.
		int32 Count = (bFirst || Dry >= 4 || FMath::FRand() < .22f + .12f * Tier ? 1 : 0) + (FMath::FRand() < .06f * Tier ? 1 : 0);
		TArray<FAshenItem> Lot;
		for (const FAshenRelic& Each : RelicsOf(Raid))
		{
			// Relics from the later faces are stronger.
			Lot.Add(MakeRelic(Each.Id, Floor + 3 * (Tier - 1)));
		}
		TArray<FAshenItem> Missing = Lot.FilterByPredicate([&](const FAshenItem& Each)
		{
			auto Same = [&Each](const FAshenItem& Own) { return !Own.Relic.IsNone() && Own.Name == Each.Name; };
			return !Who.Worn.ContainsByPredicate(Same) && !Who.Bag.ContainsByPredicate(Same) && !Data->Stash.ContainsByPredicate(Same);
		});
		for (; Count > 0; --Count)
		{
			TArray<FAshenItem>& From = Missing.Num() ? Missing : Lot;
			const int32 Which = FMath::RandHelper(From.Num());
			Said += TEXT("   RELIC:");
			Take(From[Which]);
			From.RemoveAt(Which);
			Who.RaidDry.Add(Raid, 0);
		}
		Said = FString::Printf(TEXT("%s+%d Cinders, %d Boss Cores, %d %s%s and%s"), bFirst ? TEXT("FIRST VICTORY.  ") : TEXT(""), Gold, 2 + Tier, Tier, Def->Mark, Tier > 1 ? TEXT("s") : TEXT(""), *Said);
	}
	Earn(Floor, bScout ? 120 : 260 + 180 * Tier);
	Save();
	return Said;
}

FString UAshenGame::BuyRelic(FName Raid, FName Id)
{
	FAshenCharacter& Who = Hero();
	int32& Marks = Who.RaidMarks.FindOrAdd(Raid);
	if (Marks < RelicPrice)
	{
		return TEXT("Not enough marks yet");
	}
	if (Who.Bag.Num() >= BagSpace())
	{
		return TEXT("Your bag is full");
	}
	Marks -= RelicPrice;
	const FAshenItem Item = MakeRelic(Id, RaidFloor(Raid));
	Note(Item);
	Who.Bag.Add(Item);
	Save();
	return Item.Name + TEXT(" is yours");
}
