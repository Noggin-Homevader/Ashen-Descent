#include "AshenSave.h"

#include "AshenData.h"

// The bag's tools, and levels, attributes and the skill tree, as the web game has them.

float UAshenGame::Score(const FAshenItem& Item)
{
	// Health here is about a tenth of the web game's, so it weighs ten times as much.
	return Item.Damage * 3.f + Item.Armor * 2.f + Item.Health * 2.5f + Item.Mana * 0.2f + Item.Crit * 1.5f + Item.Speed;
}

const FAshenItem* UAshenGame::Displaced(const FAshenItem& Item)
{
	const FAshenItem* First = nullptr;
	int32 Count = 0;
	for (const FAshenItem& Worn : Hero().Worn)
	{
		if (Worn.Slot == Item.Slot)
		{
			First = First ? First : &Worn;
			++Count;
		}
	}
	return Count >= (Item.Slot == TEXT("Ring") ? 2 : 1) ? First : nullptr;
}

bool UAshenGame::IsUpgrade(const FAshenItem& Item)
{
	if (!CannotEquip(Item).IsEmpty())
	{
		return false;
	}
	const FAshenItem* Worn = Displaced(Item);
	return !Worn || Score(Item) > Score(*Worn) + 0.5f;
}

int32 UAshenGame::EquipBest()
{
	int32 Count = 0;
	while (Count < 40)
	{
		const int32 Index = Hero().Bag.IndexOfByPredicate([this](const FAshenItem& Item) { return IsUpgrade(Item); });
		if (Index == INDEX_NONE || !Equip(Index))
		{
			break;
		}
		++Count;
	}
	return Count;
}

void UAshenGame::ToggleLock(int32 Index, bool bWorn)
{
	TArray<FAshenItem>& Items = bWorn ? Hero().Worn : Hero().Bag;
	if (Items.IsValidIndex(Index))
	{
		Items[Index].Locked = !Items[Index].Locked;
		Save();
	}
}

void UAshenGame::ToggleSalvageRule(int32 Rarity)
{
	Hero().SalvageRules ^= 1 << FMath::Clamp(Rarity, 0, 3);
	Save();
}

bool UAshenGame::CanSalvage(const FAshenItem& Item, bool bInTown) const
{
	return !Item.Locked && (bInTown || Item.Rarity < 3);
}

const TArray<FAshenMaterial>& UAshenGame::Materials()
{
	static const TArray<FAshenMaterial> All = {
#include "AshenStock.inl"
	};
	return All;
}

TMap<FName, int32> UAshenGame::SalvageYield(const FAshenItem& Item)
{
	// Seeded by the piece, so what the card promises is what comes out.
	FRandomStream Random(GetTypeHash(FString::Printf(TEXT("%s|%d|%s|%.0f%.0f%.0f%.0f%.0f%.0f"), *Item.Name, Item.Level, *Item.Slot.ToString(),
		Item.Damage, Item.Health, Item.Mana, Item.Armor, Item.Crit, Item.Speed)));
	const int32 Tier = Item.Level < 15 ? 1 : Item.Level < 30 ? 2 : Item.Level < 45 ? 3 : Item.Level < 60 ? 4 : 5;
	TMap<FName, int32> Out;
	auto Add = [&Out, &Random, Tier](const TCHAR* Kind, int32 Count)
	{
		if (Count <= 0)
		{
			return;
		}
		const int32 Wanted = Random.FRand() < 0.25f ? FMath::Max(1, Tier - 1) : Tier;
		const FString Group = FString::Printf(TEXT("%s%d"), Kind, Wanted);
		TArray<const TCHAR*> Choices;
		for (const FAshenMaterial& Material : Materials())
		{
			if (Group == Material.Kind)
			{
				Choices.Add(Material.Key);
			}
		}
		if (Choices.Num())
		{
			Out.FindOrAdd(Choices[Random.RandHelper(Choices.Num())]) += Count;
		}
	};

	const bool bLucky = Random.FRand() < 0.1f;
	auto Give = [&Add, &Item, bLucky](const TCHAR* Kind, int32 Count)
	{
		Add(Kind, (Count + (Item.Rarity == 0 ? 1 : 0)) * (bLucky ? 2 : 1));
	};
	const FString& Base = Item.Base;
	const bool bMetal = Item.Class == TEXT("Warrior") || Item.Class == TEXT("Paladin");
	const bool bCloth = Item.Class == TEXT("Mage") || Item.Class == TEXT("Necromancer");
	if (Item.Slot == TEXT("Weapon"))
	{
		if (Base.Contains(TEXT("Axe")) || Base.Contains(TEXT("Mace")) || Base.Contains(TEXT("hammer")) || Base.Contains(TEXT("Maul"))
			|| Base.Contains(TEXT("Spear")) || Base.Contains(TEXT("Halberd")))
		{
			Give(TEXT("metal"), 3);
			Give(TEXT("wood"), 2);
		}
		else if (Base == TEXT("Scythe"))
		{
			Give(TEXT("metal"), 2);
			Give(TEXT("wood"), 2);
		}
		else if (Base.Contains(TEXT("bow")) && Base != TEXT("Crossbow"))
		{
			Give(TEXT("wood"), 3);
			Give(TEXT("cloth"), 1);
		}
		else if (Base == TEXT("Crossbow") || Base == TEXT("Repeater"))
		{
			Give(TEXT("wood"), 2);
			Give(TEXT("metal"), 2);
		}
		else if (Base.Contains(TEXT("Staff")) || Base.Contains(TEXT("Wand")) || Base == TEXT("Orb"))
		{
			Give(TEXT("wood"), 3);
			Give(TEXT("gem"), Random.FRand() < 0.5f ? 1 : 0);
		}
		else
		{
			Give(TEXT("metal"), 3);
			Give(TEXT("leather"), 1);
		}
	}
	else if (Item.Slot == TEXT("Offhand"))
	{
		if (bMetal)
		{
			Give(TEXT("metal"), 2);
			Give(TEXT("wood"), 1);
			Give(TEXT("leather"), 1);
		}
		else if (Item.Class == TEXT("Ranger"))
		{
			Give(TEXT("leather"), 2);
			Give(TEXT("wood"), 1);
		}
		else if (Item.Class == TEXT("Rogue"))
		{
			Give(TEXT("metal"), 2);
			Give(TEXT("leather"), 1);
		}
		else
		{
			Give(TEXT("gem"), 1);
			Give(TEXT("metal"), 1);
			Give(TEXT("cloth"), 1);
		}
	}
	else if (Item.Slot == TEXT("Ring") || Item.Slot == TEXT("Amulet"))
	{
		Give(TEXT("metal"), 1);
		Give(TEXT("gem"), 1);
	}
	else if (Item.Slot == TEXT("Cape"))
	{
		Give(TEXT("cloth"), 2);
		Give(TEXT("metal"), Random.FRand() < 0.5f ? 1 : 0);
	}
	else
	{
		const TCHAR* Weight = bMetal ? TEXT("metal") : bCloth ? TEXT("cloth") : TEXT("leather");
		Give(Weight, Item.Slot == TEXT("Armor") ? 3 : Item.Slot == TEXT("Legs") || Item.Slot == TEXT("Helm") ? 2 : 1);
		Give(bCloth ? TEXT("leather") : TEXT("cloth"), 1);
	}
	if (Item.Rarity == 1)
	{
		Out.FindOrAdd(TEXT("dust")) += Random.FRand() < 0.5f ? 2 : 1;
	}
	else if (Item.Rarity == 2)
	{
		Out.FindOrAdd(TEXT("shard")) += 1;
		Out.FindOrAdd(TEXT("dust")) += 1;
	}
	else if (Item.Rarity >= 3)
	{
		Out.FindOrAdd(TEXT("soul")) += 1;
	}
	return Out;
}

FString UAshenGame::Salvage(const TArray<int32>& BagIndices, bool bInTown)
{
	TArray<int32> Picks = BagIndices;
	Picks.Sort([](int32 A, int32 B) { return A > B; });
	FAshenCharacter& Who = Hero();
	TMap<FName, int32> Total;
	int32 Count = 0, Last = INDEX_NONE;
	for (const int32 Index : Picks)
	{
		if (Index == Last || !Who.Bag.IsValidIndex(Index) || !CanSalvage(Who.Bag[Index], bInTown))
		{
			continue;
		}
		Last = Index;
		for (const TPair<FName, int32>& Each : SalvageYield(Who.Bag[Index]))
		{
			Total.FindOrAdd(Each.Key) += Each.Value;
			int32& Held = Who.Materials.FindOrAdd(Each.Key);
			Held = FMath::Min(999, Held + Each.Value);
		}
		Who.Bag.RemoveAt(Index);
		++Count;
	}
	if (!Count)
	{
		return TEXT("Nothing to salvage");
	}
	Save();
	FString Message = FString::Printf(TEXT("Salvaged %d:"), Count);
	for (const TPair<FName, int32>& Each : Total)
	{
		const FAshenMaterial* Material = Materials().FindByPredicate([&Each](const FAshenMaterial& M) { return Each.Key == M.Key; });
		Message += FString::Printf(TEXT("  %d %s"), Each.Value, Material ? Material->Name : *Each.Key.ToString());
	}
	return Message;
}

TArray<int32> UAshenGame::SalvageAllPicks(bool bInTown)
{
	TArray<int32> Picks;
	const FAshenCharacter& Who = Hero();
	for (int32 Index = 0; Index < Who.Bag.Num(); ++Index)
	{
		if ((Who.SalvageRules & (1 << FMath::Clamp(Who.Bag[Index].Rarity, 0, 3))) && CanSalvage(Who.Bag[Index], bInTown))
		{
			Picks.Add(Index);
		}
	}
	return Picks;
}

// ---- levels and skills

int32 UAshenGame::ExperienceFor(int32 Level)
{
	return FMath::RoundToInt(30.f * FMath::Pow(static_cast<float>(Level), 1.7f) + 15.f * Level);
}

int32 UAshenGame::Earn(int32 Floor, int32 Base)
{
	FAshenCharacter& Who = Hero();
	Grow(Who);
	// Deeper is worth more; far above or below the hero's level, more or less again.
	const float Gap = FMath::Clamp(1.f + (Floor * 3 + 2 - Who.Level) * 0.12f, 0.5f, 2.2f);
	Who.Experience += FMath::Max(1, FMath::RoundToInt(Base * (1.f + Floor * 0.25f) * Gap));
	int32 Gained = 0;
	while (Who.Experience >= ExperienceFor(Who.Level))
	{
		Who.Experience -= ExperienceFor(Who.Level);
		++Who.Level;
		++Who.SkillPoints;
		++Gained;
	}
	return Gained;
}

const TMap<FName, FAshenTreeRow>& UAshenGame::SkillTree()
{
	if (Tree.IsEmpty())
	{
		TArray<FName> Names;
		TArray<FAshenTreeRow> Rows;
		AshenData::Rows(TEXT("DT_SkillTree"), Names, Rows);
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			Tree.Add(Names[Index], Rows[Index]);
		}
	}
	return Tree;
}

namespace
{
	/** The two skills at the head of the first tab's columns: every hero starts with them. */
	TArray<FName> Starters(const TMap<FName, FAshenTreeRow>& Tree, FName Path)
	{
		TArray<FName> Found;
		for (int32 Column = 0; Column < 2; ++Column)
		{
			for (const TPair<FName, FAshenTreeRow>& Each : Tree)
			{
				if (Each.Value.Path == Path && Each.Value.Tab == TEXT("m") && Each.Value.Column == Column && Each.Value.Tier == 0)
				{
					Found.Add(Each.Key);
				}
			}
		}
		return Found;
	}
}

void UAshenGame::Grow(FAshenCharacter& Who)
{
	if (Who.Level <= 0)
	{
		// Monsters already slain count toward the level.
		int32 Experience = Who.Kills * 12;
		Who.Level = 1;
		while (Experience >= ExperienceFor(Who.Level))
		{
			Experience -= ExperienceFor(Who.Level);
			++Who.Level;
		}
		Who.Experience = Experience;
		Who.SkillPoints = Who.Level - 1;
	}
	TArray<FName> Names;
	TArray<FAshenPathRow> Paths;
	AshenData::Rows(TEXT("DT_Paths"), Names, Paths);
	const int32 Current = Names.IndexOfByKey(Who.Path);
	if (Current != INDEX_NONE && Paths[Current].HeroClass == Who.HeroClass)
	{
		return;
	}
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		if (Paths[Index].HeroClass == Who.HeroClass)
		{
			Who.Path = Names[Index];
			Who.Ranks.Reset();
			Who.Bar.Reset();
			for (const FName& Skill : Starters(SkillTree(), Who.Path))
			{
				Who.Ranks.Add(Skill, 1);
				Who.Bar.Add(Skill);
			}
			return;
		}
	}
}

FAshenPathRow UAshenGame::Path()
{
	return Hero().Path.IsNone() ? FAshenPathRow() : AshenData::Row<FAshenPathRow>(TEXT("DT_Paths"), Hero().Path);
}

void UAshenGame::ShapeHero(const FAshenPerson& Person, FName Calling)
{
	Hero().Person = Person;
	Hero().Person.Shaped = true;
	if (!Calling.IsNone())
	{
		SetPath(Calling);
	}
	Save();
}

void UAshenGame::SetPath(FName PathName)
{
	FAshenCharacter& Who = Hero();
	if (Who.Path == PathName)
	{
		return;
	}
	Who.Path = PathName;
	Respec();
}

void UAshenGame::Respec()
{
	FAshenCharacter& Who = Hero();
	Who.Ranks.Reset();
	Who.Bar.Reset();
	Who.SkillPoints = FMath::Max(Who.Level - 1, 0);
	for (const FName& Skill : Starters(SkillTree(), Who.Path))
	{
		Who.Ranks.Add(Skill, 1);
		Who.Bar.Add(Skill);
	}
	Save();
}

FAshenAttributes UAshenGame::Attributes()
{
	// Strength, Dexterity, Vitality, Energy, Luck. The class's own is 3 and grows every level; the two the path
	// is built on grow every other level.
	const TCHAR* Names[] = { TEXT("str"), TEXT("dex"), TEXT("vit"), TEXT("ene"), TEXT("lck") };
	const FName Class = Hero().HeroClass;
	const int32 Main = Class == TEXT("Warrior") ? 0 : Class == TEXT("Paladin") ? 2 : Class == TEXT("Rogue") || Class == TEXT("Ranger") ? 1 : 3;
	const int32 Level = FMath::Max(Hero().Level, 1);
	FAshenAttributes Out;
	Out.Value[Main] = 3 + Level - 1;
	const FAshenPathRow Way = Path();
	for (int32 Index = 0; Index < Way.Recommended.Num() && Index < 2; ++Index)
	{
		for (int32 Which = 0; Which < 5; ++Which)
		{
			if (Which != Main && Way.Recommended[Index] == Names[Which])
			{
				Out.Value[Which] += (Level - Index) / 2;
			}
		}
	}
	for (int32 Which = 0; Which < 5; ++Which)
	{
		Out.Value[Which] += FMath::RoundToInt(DishGives(Names[Which]));
	}
	return Out;
}

int32 UAshenGame::Rank(FName Skill)
{
	return Hero().Ranks.FindRef(Skill);
}

int32 UAshenGame::LevelFor(const FString& Tab, int32 Tier)
{
	const int32 Main[] = { 1, 8, 18, 35 }, Sub[] = { 3, 12, 24, 40 }, Dual[] = { 2, 10, 20, 30 };
	const int32 Row = FMath::Clamp(Tier, 0, 3);
	return Tab == TEXT("m") ? Main[Row] : Tab == TEXT("s") ? Sub[Row] : Dual[Row];
}

FString UAshenGame::CannotLearn(FName Skill)
{
	const FAshenTreeRow* Row = SkillTree().Find(Skill);
	if (!Row || Row->Path != Hero().Path)
	{
		return TEXT("Not your path");
	}
	const int32 Have = Rank(Skill);
	if (Have >= MaxRank)
	{
		return TEXT("Skill is at the max level");
	}
	if (!Have)
	{
		if (Row->Tier > 0)
		{
			for (const TPair<FName, FAshenTreeRow>& Above : SkillTree())
			{
				if (Above.Value.Path == Row->Path && Above.Value.Tab == Row->Tab && Above.Value.Column == Row->Column
					&& Above.Value.Tier == Row->Tier - 1 && !Rank(Above.Key))
				{
					return TEXT("Learn ") + Above.Value.DisplayName + TEXT(" first");
				}
			}
		}
		if (Hero().Level < LevelFor(Row->Tab, Row->Tier))
		{
			return FString::Printf(TEXT("Requires level %d"), LevelFor(Row->Tab, Row->Tier));
		}
	}
	return Hero().SkillPoints > 0 ? FString() : FString(TEXT("Need a skill point"));
}

bool UAshenGame::Learn(FName Skill)
{
	if (!CannotLearn(Skill).IsEmpty())
	{
		return false;
	}
	FAshenCharacter& Who = Hero();
	--Who.SkillPoints;
	int32& Have = Who.Ranks.FindOrAdd(Skill);
	if (++Have == 1)
	{
		if (const int32 Free = FreePlace(); Free != INDEX_NONE)
		{
			PutOnBar(Skill, Free);
		}
	}
	Save();
	return true;
}

int32 UAshenGame::FreePlace()
{
	const TArray<FName>& Bar = Hero().Bar;
	const int32 Gap = Bar.IndexOfByKey(NAME_None);
	return Gap != INDEX_NONE ? Gap : Bar.Num() < BarSize ? Bar.Num() : INDEX_NONE;
}

bool UAshenGame::PutOnBar(FName Skill, int32 Place)
{
	TArray<FName>& Bar = Hero().Bar;
	if (Place < 0 || Place >= BarSize || Rank(Skill) <= 0)
	{
		return false;
	}
	while (Bar.Num() <= Place)
	{
		Bar.Add(NAME_None);
	}
	// Whatever stood there goes where this one came from.
	const int32 From = Bar.IndexOfByKey(Skill);
	const FName Was = Bar[Place];
	if (From != INDEX_NONE)
	{
		Bar[From] = Was;
	}
	Bar[Place] = Skill;
	while (Bar.Num() && Bar.Last().IsNone())
	{
		Bar.Pop();
	}
	Save();
	return true;
}

void UAshenGame::ClearBar(int32 Place)
{
	TArray<FName>& Bar = Hero().Bar;
	if (Bar.IsValidIndex(Place))
	{
		// The others keep their keys.
		Bar[Place] = NAME_None;
		while (Bar.Num() && Bar.Last().IsNone())
		{
			Bar.Pop();
		}
		Save();
	}
}

void UAshenGame::ToggleBar(FName Skill)
{
	if (const int32 Place = Hero().Bar.IndexOfByKey(Skill); Place != INDEX_NONE)
	{
		ClearBar(Place);
	}
	else
	{
		PutOnBar(Skill, FreePlace());
	}
}
