#include "AshenSave.h"
#include "AshenStyle.h"
#include "AshenMeter.h"

#include "AshenData.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SaveName = TEXT("AshenDescent");

	bool HasAny(const FString& Text, std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Text.Contains(Word))
			{
				return true;
			}
		}
		return false;
	}

	/** Which way of holding and swinging a named base gets. */
	FName ModelFor(const FString& Base)
	{
		if (HasAny(Base, { TEXT("Greatsword"), TEXT("Greataxe"), TEXT("War Maul"), TEXT("Warcleaver"), TEXT("Scythe") }))
		{
			return TEXT("Greataxe");
		}
		if (HasAny(Base, { TEXT("Dagger"), TEXT("Shiv"), TEXT("Stiletto"), TEXT("Kris"), TEXT("Sai"), TEXT("Knife") }))
		{
			return TEXT("Daggers");
		}
		if (Base.Contains(TEXT("Staff")))
		{
			return TEXT("Staff");
		}
		if (Base.Contains(TEXT("Wand")))
		{
			return TEXT("Wand");
		}
		if (Base == TEXT("Orb"))
		{
			return TEXT("Orb");
		}
		if (HasAny(Base, { TEXT("Crossbow"), TEXT("Repeater") }))
		{
			return TEXT("Crossbow");
		}
		if (HasAny(Base, { TEXT("bow"), TEXT("Bow") }))
		{
			return TEXT("Bow");
		}
		if (HasAny(Base, { TEXT("Spear"), TEXT("Halberd") }))
		{
			return TEXT("Spear");
		}
		return TEXT("Longsword");
	}

	/** Weapons only some classes may hold; the rest are shared. */
	TArray<FName> WeaponClasses(const FString& Base)
	{
		struct FOwn { const TCHAR* Base; const TCHAR* Class; };
		const FOwn Own[] = { { TEXT("Warcleaver"), TEXT("Warrior") }, { TEXT("Berserker Axe"), TEXT("Warrior") }, { TEXT("Holy Blade"), TEXT("Paladin") },
			{ TEXT("Oathhammer"), TEXT("Paladin") }, { TEXT("Sunburst Staff"), TEXT("Paladin") }, { TEXT("Shadow Kris"), TEXT("Rogue") },
			{ TEXT("Twin Sai"), TEXT("Rogue") }, { TEXT("Elven Longbow"), TEXT("Ranger") }, { TEXT("Dragonhorn Bow"), TEXT("Ranger") },
			{ TEXT("Repeater"), TEXT("Ranger") }, { TEXT("Arcane Staff"), TEXT("Mage") }, { TEXT("Elemental Staff"), TEXT("Mage") },
			{ TEXT("Orb"), TEXT("Mage") }, { TEXT("Orb"), TEXT("Shaman") }, { TEXT("Skull Staff"), TEXT("Necromancer") },
			{ TEXT("Scythe"), TEXT("Necromancer") }, { TEXT("Ritual Knife"), TEXT("Necromancer") }, { TEXT("Totem Staff"), TEXT("Shaman") },
			{ TEXT("Spirit Wand"), TEXT("Shaman") } };
		TArray<FName> Classes;
		for (const FOwn& Each : Own)
		{
			if (Base == Each.Base)
			{
				Classes.Add(Each.Class);
			}
		}
		return Classes;
	}

	/** The slots in the order a sorted bag lists them. */
	const TCHAR* SlotOrder[] = { TEXT("Weapon"), TEXT("Offhand"), TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"),
		TEXT("Feet"), TEXT("Cape"), TEXT("Amulet"), TEXT("Ring") };

	void Improve(FAshenItem& Item, int32 Stat, float Quality)
	{
		// Shares of a hundred grow gently with depth, or there would soon be more than a hundred of them.
		const float Gentle = Quality > 1.f ? FMath::Pow(Quality, 0.6f) : Quality;
		switch (Stat)
		{
		case 0: Item.Damage += FMath::RoundToFloat(5.f * Quality); break;
		case 1: Item.Health += FMath::Max(1.f, FMath::RoundToFloat(Quality)); break;
		case 2: Item.Mana += FMath::RoundToFloat(8.f * Quality); break;
		case 3: Item.Armor += FMath::RoundToFloat(3.f * Gentle); break;
		case 4: Item.Crit += FMath::RoundToFloat(4.f * Gentle); break;
		default: Item.Speed += FMath::RoundToFloat(3.f * Gentle); break;
		}
	}

	int32 StatNamed(FName Name)
	{
		if (Name == TEXT("hp") || Name == TEXT("vit")) return 1;
		if (Name == TEXT("mp") || Name == TEXT("ene") || Name == TEXT("cdr")) return 2;
		if (Name == TEXT("arm") || Name == TEXT("blk")) return 3;
		if (Name == TEXT("crit") || Name == TEXT("lck")) return 4;
		if (Name == TEXT("spd") || Name == TEXT("dex")) return 5;
		return 0;
	}

	/** Restored share of health or mana, by potion row. */
	float Strength(FName Potion)
	{
		if (Potion == TEXT("hp0")) return 0.22f;
		if (Potion == TEXT("mp0")) return 0.3f;
		if (Potion == TEXT("hp")) return 0.4f;
		if (Potion == TEXT("mp")) return 0.6f;
		if (Potion == TEXT("hp2")) return 0.6f;
		if (Potion == TEXT("mp3")) return 1.f;
		return 0.85f;
	}
}

bool FAshenItem::IsTwoHanded() const
{
	return Slot == TEXT("Weapon") && HasAny(Base, { TEXT("Greatsword"), TEXT("Greataxe"), TEXT("War Maul"), TEXT("Warcleaver"),
		TEXT("Scythe"), TEXT("Spear"), TEXT("Halberd") });
}

bool FAshenItem::UsableBy(FName HeroClass) const
{
	if (!Relic.IsNone())
	{
		return true;
	}
	const TArray<FName> Own = Slot == TEXT("Weapon") ? WeaponClasses(Base) : TArray<FName>();
	if (!Own.IsEmpty())
	{
		return Own.Contains(HeroClass);
	}
	// A shared weapon has no class; a legendary or a piece of armour keeps its own.
	return Class.IsNone() || Class == HeroClass;
}

FString FAshenItem::WhoCanUse() const
{
	if (!Relic.IsNone())
	{
		return TEXT("A relic: any class");
	}
	TArray<FName> Own = Slot == TEXT("Weapon") ? WeaponClasses(Base) : TArray<FName>();
	if (Own.IsEmpty() && !Class.IsNone())
	{
		Own.Add(Class);
	}
	if (Own.IsEmpty())
	{
		return TEXT("Any class");
	}
	return FString::JoinBy(Own, TEXT(" / "), [](FName Name) { return AshenStyle::Said(Name); }) + TEXT(" only");
}

FString FAshenItem::SlotName() const
{
	if (Slot == TEXT("Helm")) return TEXT("Head");
	if (Slot == TEXT("Armor")) return TEXT("Chest");
	if (Slot == TEXT("Offhand")) return TEXT("Off-hand");
	return AshenStyle::Said(Slot);
}

FString FAshenItem::Describe() const
{
	const TCHAR* Rarities[] = { TEXT("Common"), TEXT("Magic"), TEXT("Rare"), TEXT("Legendary") };
	FString Text = FString::Printf(TEXT("%s  (%s %s)"), *Name, Rarities[FMath::Clamp(Rarity, 0, 3)], *SlotName());
	auto Add = [&Text](float Value, const TCHAR* Format)
	{
		if (Value > 0.f)
		{
			Text += FString(TEXT("  ")) + FString(Format).Replace(TEXT("#"), *FString::FromInt(FMath::RoundToInt(Value)));
		}
	};
	Add(Damage, TEXT("+#% damage"));
	Add(Health * FAshenMeter::Told, TEXT("+# health"));
	Add(Mana, TEXT("+# mana"));
	Add(Armor, TEXT("+#% armor"));
	Add(Crit, TEXT("+#% crit"));
	Add(Speed, TEXT("+#% speed"));
	Add(Cooldown, TEXT("+#% cooldown"));
	for (const TPair<FName, float>& Each : Effects)
	{
		Text += FString::Printf(TEXT("  %.0f%% %s"), Each.Value, *UAshenGame::EffectName(Each.Key));
	}
	return Text;
}

UAshenGame* UAshenGame::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UAshenGame>() : nullptr;
}

void UAshenGame::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Data = Cast<UAshenSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveName, 0));
	if (!Data)
	{
		Data = NewObject<UAshenSaveGame>(this);
	}
	Data->Heroes.SetNum(SlotCount);

	// Items saved before they carried a kind and a class.
	TArray<FName> LegendaryNames, BaseNames;
	TArray<FAshenLegendaryRow> Legendaries;
	TArray<FAshenItemBaseRow> Bases;
	AshenData::Rows(TEXT("DT_Legendaries"), LegendaryNames, Legendaries);
	AshenData::Rows(TEXT("DT_ItemBases"), BaseNames, Bases);
	auto Bring = [&Legendaries, &Bases](TArray<FAshenItem>& Items, FName Owner)
	{
		for (FAshenItem& Item : Items)
		{
			if (!Item.Base.IsEmpty())
			{
				continue;
			}
			const FAshenLegendaryRow* Named = Legendaries.FindByPredicate([&Item](const FAshenLegendaryRow& Row) { return Row.DisplayName == Item.Name; });
			Item.Base = Named ? Named->BaseItem : Item.Name;
			if (Item.Slot == TEXT("Weapon"))
			{
				Item.Model = ModelFor(Item.Base);
				Item.Class = Named ? FName(*Named->HeroClass) : NAME_None;
				continue;
			}
			Item.Class = Owner;
			if (Owner.IsNone())
			{
				// In the stash: the class is known if only one class makes such a piece.
				TSet<FName> Makers;
				for (const FAshenItemBaseRow& Row : Bases)
				{
					if (Row.Slot == Item.Slot && Row.ItemName == Item.Name)
					{
						Makers.Add(Row.HeroClass);
					}
				}
				if (Makers.Num() == 1)
				{
					Item.Class = *Makers.CreateConstIterator();
				}
			}
		}
	};
	for (FAshenCharacter& Saved : Data->Heroes)
	{
		Bring(Saved.Worn, Saved.HeroClass);
		Bring(Saved.Bag, Saved.HeroClass);
	}
	Bring(Data->Stash, NAME_None);
	// Bows were once held as spears.
	auto Rehold = [](TArray<FAshenItem>& Items)
	{
		for (FAshenItem& Item : Items)
		{
			if (Item.Slot == TEXT("Weapon"))
			{
				Item.Model = ModelFor(Item.Base);
			}
		}
	};
	for (FAshenCharacter& Saved : Data->Heroes)
	{
		Rehold(Saved.Worn);
		Rehold(Saved.Bag);
	}
	Rehold(Data->Stash);
	for (FAshenCharacter& Saved : Data->Heroes)
	{
		if (Saved.Used)
		{
			Grow(Saved);
		}
	}

	Grow(Guest);
	// Opening a dungeon level directly carries on with the last character played.
	if (Data->Heroes.IsValidIndex(Data->LastSlot) && Data->Heroes[Data->LastSlot].Used)
	{
		Slot = Data->LastSlot;
	}
	Guest.Name = TEXT("Guest");
}

FAshenCharacter& UAshenGame::Hero()
{
	return Data->Heroes.IsValidIndex(Slot) ? Data->Heroes[Slot] : Guest;
}

void UAshenGame::Save()
{
	UGameplayStatics::SaveGameToSlot(Data, SaveName, 0);
}

bool UAshenGame::CreateHero(int32 InSlot, FName HeroClass, const FString& Name)
{
	if (!Data->Heroes.IsValidIndex(InSlot) || Data->Heroes[InSlot].Used)
	{
		return false;
	}
	FAshenCharacter New;
	New.Used = true;
	New.HeroClass = HeroClass;
	New.Name = Name.TrimStartAndEnd().IsEmpty() ? AshenStyle::Said(HeroClass) : Name.TrimStartAndEnd().Left(20);
	New.Gold = 100;
	New.Potions.Add(TEXT("hp0"), 2);

	// Every hero starts with the first weapon of their class.
	TArray<FName> Names;
	TArray<FAshenItemBaseRow> Bases;
	AshenData::Rows(TEXT("DT_ItemBases"), Names, Bases);
	for (const FAshenItemBaseRow& Base : Bases)
	{
		if (Base.HeroClass == HeroClass && Base.Slot == TEXT("Weapon"))
		{
			FAshenItem Weapon;
			Weapon.Name = Base.ItemName;
			Weapon.Base = Base.ItemName;
			Weapon.Slot = Base.Slot;
			Weapon.Model = ModelFor(Base.ItemName);
			Weapon.Price = 40;
			New.Worn.Add(Weapon);
			break;
		}
	}

	Grow(New);
	Data->Heroes[InSlot] = New;
	return SelectHero(InSlot);
}

bool UAshenGame::SelectHero(int32 InSlot)
{
	if (!Data->Heroes.IsValidIndex(InSlot) || !Data->Heroes[InSlot].Used)
	{
		return false;
	}
	Slot = InSlot;
	bChosen = true;
	Data->LastSlot = InSlot;
	Restock();
	if (Hero().Board.IsEmpty())
	{
		PostQuests();
	}
	Save();
	return true;
}

void UAshenGame::DeleteHero(int32 InSlot)
{
	if (!Data->Heroes.IsValidIndex(InSlot))
	{
		return;
	}
	Data->Heroes[InSlot] = FAshenCharacter();
	if (Slot == InSlot)
	{
		Slot = INDEX_NONE;
		bChosen = false;
		Data->LastSlot = INDEX_NONE;
	}
	Save();
}

FName UAshenGame::CompanionKind()
{
	if (Hero().HeroClass == TEXT("Necromancer"))
	{
		return TEXT("abom");
	}
	return Hero().HeroClass == TEXT("Ranger") ? Hero().Pet : NAME_None;
}

bool UAshenGame::ChoosePet(FName Pet)
{
	if (Hero().HeroClass != TEXT("Ranger") || Pet == TEXT("abom"))
	{
		return false;
	}
	FAshenCharacter& Who = Hero();
	if (Who.Pet != Pet)
	{
		// Each keeps its own learning.
		if (!Who.Pet.IsNone())
		{
			Who.PetLevels.Add(Who.Pet, Who.PetLevel);
			Who.PetLearnt.Add(Who.Pet, Who.PetExperience);
		}
		const int32* Was = Who.PetLevels.Find(Pet);
		// One that has never been out is no further behind than the one it takes over from.
		Who.PetLevel = Was ? *Was : FMath::Max(Who.PetLevel, 1);
		Who.PetExperience = Was ? Who.PetLearnt.FindRef(Pet) : 0;
		if (Who.Training == Pet)
		{
			Who.Training = NAME_None;
		}
	}
	Who.Pet = Pet;
	Save();
	return true;
}

FAshenTotals UAshenGame::Totals()
{
	FAshenTotals Sum;
	for (const FAshenItem& Item : Hero().Worn)
	{
		// A broken piece gives nothing until it is mended.
		if (Item.IsBroken())
		{
			continue;
		}
		Sum.CooldownCut += Item.Cooldown;
		for (const TPair<FName, float>& Each : Item.Effects)
		{
			Sum.Effects.FindOrAdd(Each.Key) += Each.Value;
		}
		Sum.Health += Item.Health;
		Sum.Mana += Item.Mana;
		Sum.Damage += Item.Damage * (Item.Second ? 0.6f : 1.f);
		Sum.Speed += Item.Second ? 4.f : 0.f;
		Sum.Armor += Item.Armor;
		Sum.Crit += Item.Crit;
		Sum.Speed += Item.Speed;
	}
	// Levels, attributes and the path, in the web game's proportions on this hero's smaller numbers.
	const int32 Level = FMath::Max(Hero().Level, 1);
	const FAshenAttributes Attribute = Attributes();
	const int32 Strength = Attribute.Value[0] - 1, Dexterity = Attribute.Value[1] - 1, Vitality = Attribute.Value[2] - 1,
		Energy = Attribute.Value[3] - 1, Luck = Attribute.Value[4] - 1;
	const float Scale = BaseHealth() / 80.f;
	const FAshenPathRow Way = Path();
	Sum.Health += FMath::RoundToFloat((5.f * (Level - 1) + 2.f * Strength + 5.f * Vitality + Way.Health) * Scale);
	Sum.Mana += 4.f * (Level - 1) + 4.f * Energy;
	Sum.Damage += 8.f * (Level - 1) + 2.f * Way.Damage;
	Sum.Armor += 0.35f * Strength + 0.5f * Vitality + Way.Armor;
	Sum.Speed += 0.25f * Dexterity;
	Sum.Crit += 0.3f * Luck;
	Sum.CooldownCut += FMath::Min(0.1f * Energy, 25.f);
	AddSets(Sum);
	Sum.CooldownCut = FMath::Min(Sum.CooldownCut, 45.f);
	if (Hero().Meal > 0)
	{
		Sum.Health += FMath::RoundToFloat((BaseHealth() + Sum.Health) * 0.08f);
	}
	Sum.Armor += DishGives(TEXT("arm"));
	Sum.Speed += DishGives(TEXT("spd"));
	Sum.Crit += DishGives(TEXT("crt"));
	Sum.CooldownCut += DishGives(TEXT("cdr"));
	Sum.Armor = FMath::Clamp(Sum.Armor, 0.f, 60.f);
	Sum.Speed = FMath::Min(Sum.Speed, 40.f);
	Sum.Crit = FMath::Min(Sum.Crit, 70.f);
	return Sum;
}

float UAshenGame::BaseHealth()
{
	// The game's hero row is a Warrior; other classes keep the web game's proportions to it.
	const float Base = AshenData::Row<FAshenCombatantRow>(TEXT("DT_GameCombatants"), TEXT("Hero")).Health;
	const float Class = AshenData::Row<FAshenClassRow>(TEXT("DT_Classes"), Hero().HeroClass).Health;
	return Class > 0.f ? FMath::RoundToFloat(Base * Class / 120.f) : Base;
}

float UAshenGame::BaseMana()
{
	const float Base = AshenData::Row<FAshenCombatantRow>(TEXT("DT_GameCombatants"), TEXT("Hero")).Mana;
	const float Class = AshenData::Row<FAshenClassRow>(TEXT("DT_Classes"), Hero().HeroClass).Mana;
	return Class > 0.f ? Base - 40.f + Class : Base;
}

FAshenItem UAshenGame::MakePlain(int32 Floor, int32 Rarity, FName Slot_, const FString& Base, FName HeroClass)
{
	FAshenItem Item;
	Item.Level = FMath::Max(Floor, 1);
	Item.Name = Base;
	Item.Base = Base;
	Item.Slot = Slot_;
	if (Slot_ == TEXT("Weapon"))
	{
		Item.Model = ModelFor(Base);
	}
	else
	{
		Item.Class = HeroClass;
	}
	Item.Rarity = Rarity;
	const float Scale = 1.f + 0.15f * (FMath::Max(Floor, 1) - 1);
	const float Multipliers[] = { 1.f, 1.6f, 2.4f, 3.5f };
	const float Quality = Multipliers[Rarity] * Scale;
	Item.Price = FMath::RoundToInt(40.f * Multipliers[Rarity] * Multipliers[Rarity] * Scale);

	// What each piece is for. Numbers are smaller where there are more pieces to wear.
	auto Give = [&Item, Quality](int32 Stat, float Share) { Improve(Item, Stat, Quality * Share); };
	enum { Damage, Health, Mana, Armor, Crit, Speed };
	if (Item.Slot == TEXT("Weapon"))
	{
		Give(Damage, Item.IsTwoHanded() ? 2.7f : 2.f);
	}
	else if (Item.Slot == TEXT("Offhand"))
	{
		if (Item.Class == TEXT("Warrior") || Item.Class == TEXT("Paladin"))
		{
			Give(Armor, 1.f);
			Give(Health, 1.f);
		}
		else if (Item.Class == TEXT("Rogue"))
		{
			Give(Crit, 0.7f);
			Give(Damage, 0.5f);
		}
		else if (Item.Class == TEXT("Ranger"))
		{
			Give(Crit, 0.6f);
			Give(Speed, 0.6f);
		}
		else
		{
			Give(Mana, 1.f);
			Give(Damage, 0.5f);
		}
	}
	else if (Item.Slot == TEXT("Armor"))
	{
		Give(Armor, 2.f);
		Give(Health, 1.f);
	}
	else if (Item.Slot == TEXT("Helm"))
	{
		Give(Armor, 1.f);
		Give(Health, 1.f);
	}
	else if (Item.Slot == TEXT("Shoulder"))
	{
		Give(Armor, 0.7f);
	}
	else if (Item.Slot == TEXT("Hands"))
	{
		Give(Armor, 0.5f);
		Give(Crit, 0.3f);
	}
	else if (Item.Slot == TEXT("Legs"))
	{
		Give(Armor, 0.7f);
		Give(Health, 1.f);
	}
	else if (Item.Slot == TEXT("Feet"))
	{
		Give(Armor, 0.5f);
		Give(Speed, 0.7f);
	}
	else if (Item.Slot == TEXT("Amulet"))
	{
		Give(Health, 1.f);
		Give(Mana, 1.f);
	}
	else if (Item.Slot == TEXT("Cape"))
	{
		Give(Armor, 0.4f);
		Give(Health, 1.f);
	}
	else
	{
		const int32 Choices[] = { Damage, Mana, Crit };
		Give(Choices[FMath::RandHelper(3)], 1.f);
	}
	return Item;
}

FAshenItem UAshenGame::MakeItem(int32 Floor, bool bFromBoss, bool bOwnClassOnly, int32 OfRarity)
{
	// One drop in five is another class's.
	FName HeroClass = Hero().HeroClass;
	if (!bOwnClassOnly && FMath::FRand() < 0.2f)
	{
		const TCHAR* Classes[] = { TEXT("Warrior"), TEXT("Mage"), TEXT("Rogue"), TEXT("Paladin"), TEXT("Ranger"), TEXT("Necromancer"), TEXT("Shaman") };
		HeroClass = Classes[FMath::RandHelper(UE_ARRAY_COUNT(Classes))];
	}
	const float Roll = FMath::FRand();
	int32 Rarity = Roll < (bFromBoss ? 0.2f : 0.03f) ? 3 : Roll < (bFromBoss ? 0.6f : 0.15f) ? 2 : Roll < (bFromBoss ? 1.f : 0.45f) ? 1 : 0;

	Rarity = OfRarity >= 0 ? OfRarity : Rarity;

	// Weapons drop twice as often as any other piece.
	const TCHAR* Slots[] = { TEXT("Weapon"), TEXT("Weapon"), TEXT("Offhand"), TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"),
		TEXT("Legs"), TEXT("Feet"), TEXT("Ring"), TEXT("Amulet"), TEXT("Cape") };
	const FName Kind = Slots[FMath::RandHelper(UE_ARRAY_COUNT(Slots))];
	TArray<FName> Names;
	TArray<FAshenItemBaseRow> Bases;
	AshenData::Rows(TEXT("DT_ItemBases"), Names, Bases);
	Bases.RemoveAll([HeroClass, Kind](const FAshenItemBaseRow& Base) { return Base.HeroClass != HeroClass || Base.Slot != Kind; });

	FString Name;
	FString Shape;
	FName Kind_ = Kind;
	TArray<FName> LegendaryStats;
	if (Rarity == 3)
	{
		TArray<FAshenLegendaryRow> Legendaries;
		AshenData::Rows(TEXT("DT_Legendaries"), Names, Legendaries);
		Legendaries.RemoveAll([HeroClass](const FAshenLegendaryRow& Row) { return Row.HeroClass != HeroClass.ToString(); });
		// Half of them are named weapons; the rest are the finest of their kind.
		if (!Legendaries.IsEmpty() && FMath::FRand() < 0.5f)
		{
			const FAshenLegendaryRow& Pick = Legendaries[FMath::RandHelper(Legendaries.Num())];
			Name = Pick.DisplayName;
			Shape = Pick.BaseItem;
			Kind_ = TEXT("Weapon");
			LegendaryStats = Pick.Stats;
		}
	}
	const bool bNamed = !Name.IsEmpty();
	if (!bNamed && !Bases.IsEmpty())
	{
		Shape = Bases[FMath::RandHelper(Bases.Num())].ItemName;
		// The words in front, as Ashen Descent gives them: better pieces have prouder ones.
		static const TCHAR* Plain[] = { TEXT("Rusty"), TEXT("Worn"), TEXT("Sturdy"), TEXT("Simple") };
		static const TCHAR* Finer[] = { TEXT("Keen"), TEXT("Gilded"), TEXT("Tempered"), TEXT("Frosted"), TEXT("Ember"), TEXT("Runed") };
		static const TCHAR* Finest[] = { TEXT("Stormforged"), TEXT("Voidtouched"), TEXT("Emberwrought"), TEXT("Moonlit"), TEXT("Bloodbound"), TEXT("Sunblessed") };
		Name = Rarity == 0 ? (FMath::FRand() < 0.5f ? FString() : FString(Plain[FMath::RandHelper(4)]) + TEXT(" ")) : FString(Rarity == 1 ? Finer[FMath::RandHelper(6)] : Finest[FMath::RandHelper(6)]) + TEXT(" ");
		Name += Shape;
	}
	FAshenItem Item = MakePlain(Floor, Rarity, Kind_, Shape, HeroClass);
	Item.Name = Name;
	if (bNamed)
	{
		Item.Class = HeroClass;
	}
	const float Scale = 1.f + 0.15f * (FMath::Max(Floor, 1) - 1);
	const float Quality = (Rarity >= 3 ? 3.5f : Rarity == 2 ? 2.4f : Rarity == 1 ? 1.6f : 1.f) * Scale;
	for (const FName& Stat : LegendaryStats)
	{
		Improve(Item, StatNamed(Stat), Quality);
	}
	for (int32 Extra = 0; Extra < FMath::Min(Rarity, 2); ++Extra)
	{
		Improve(Item, FMath::RandHelper(6), Scale);
	}
	return Item;
}

void UAshenGame::Hone(FAshenItem& Item, int32 Stat, float Quality)
{
	Improve(Item, Stat, Quality);
}

const FAshenItem* UAshenGame::WornIn(FName SlotWanted)
{
	return Hero().Worn.FindByPredicate([SlotWanted](const FAshenItem& Item) { return Item.Slot == SlotWanted; });
}

FString UAshenGame::CannotEquip(const FAshenItem& Item)
{
	if (!Item.UsableBy(Hero().HeroClass))
	{
		return Item.WhoCanUse();
	}
	const FAshenItem* Weapon = WornIn(TEXT("Weapon"));
	if (Item.Slot == TEXT("Offhand") && Weapon && Weapon->IsTwoHanded())
	{
		return TEXT("A two-handed weapon is equipped. Swap it first.");
	}
	// Taking up a two-handed weapon puts two things back in the bag for the one taken out.
	if (Item.IsTwoHanded() && Weapon && WornIn(TEXT("Offhand")) && Hero().Bag.Num() >= BagSpace())
	{
		return TEXT("Bag full: no room for the off-hand");
	}
	return FString();
}

bool UAshenGame::CanSecond(int32 BagIndex)
{
	const FAshenCharacter& Who = Hero();
	const FAshenItem* Main = WornIn(TEXT("Weapon"));
	if (!Who.Bag.IsValidIndex(BagIndex) || !Main || (Who.HeroClass != TEXT("Rogue") && Who.HeroClass != TEXT("Warrior") && Who.Path != TEXT("Spellblade")))
	{
		return false;
	}
	auto OneHanded = [](const FAshenItem& Item) { return Item.Slot == TEXT("Weapon") && !Item.IsTwoHanded() && (Item.Model == TEXT("Longsword") || Item.Model == TEXT("Daggers")); };
	return OneHanded(Who.Bag[BagIndex]) && OneHanded(*Main) && Who.Bag[BagIndex].UsableBy(Who.HeroClass);
}

bool UAshenGame::EquipSecond(int32 BagIndex)
{
	if (!CanSecond(BagIndex))
	{
		return false;
	}
	FAshenCharacter& Who = Hero();
	FAshenItem Item = Who.Bag[BagIndex];
	Who.Bag.RemoveAt(BagIndex);
	const int32 Off = Who.Worn.IndexOfByPredicate([](const FAshenItem& Worn) { return Worn.Slot == TEXT("Offhand"); });
	if (Off != INDEX_NONE)
	{
		FAshenItem Was = Who.Worn[Off];
		Was.Slot = Was.Second ? FName(TEXT("Weapon")) : Was.Slot;
		Was.Second = false;
		Who.Bag.Add(Was);
		Who.Worn.RemoveAt(Off);
	}
	Item.Slot = TEXT("Offhand");
	Item.Second = true;
	Who.Worn.Add(Item);
	Save();
	return true;
}

bool UAshenGame::Equip(int32 BagIndex)
{
	FAshenCharacter& Who = Hero();
	if (!Who.Bag.IsValidIndex(BagIndex) || !CannotEquip(Who.Bag[BagIndex]).IsEmpty())
	{
		return false;
	}
	const FAshenItem Item = Who.Bag[BagIndex];
	Who.Bag.RemoveAt(BagIndex);

	auto SameSlot = [&Item](const FAshenItem& Worn) { return Worn.Slot == Item.Slot; };
	int32 Same = 0;
	for (const FAshenItem& Worn : Who.Worn)
	{
		Same += SameSlot(Worn) ? 1 : 0;
	}
	// Two rings can be worn; one of anything else.
	if (Same >= (Item.Slot == TEXT("Ring") ? 2 : 1))
	{
		const int32 Old = Who.Worn.IndexOfByPredicate(SameSlot);
		Who.Bag.Insert(Who.Worn[Old], BagIndex);
		Who.Worn.RemoveAt(Old);
	}
	if (Item.IsTwoHanded())
	{
		const int32 Off = Who.Worn.IndexOfByPredicate([](const FAshenItem& Worn) { return Worn.Slot == TEXT("Offhand"); });
		if (Off != INDEX_NONE)
		{
			Who.Bag.Add(Who.Worn[Off]);
			Who.Worn.RemoveAt(Off);
		}
	}
	Who.Worn.Add(Item);
	// What was carried second is a weapon again once it is back in the bag.
	for (FAshenItem& Each : Who.Bag)
	{
		if (Each.Second)
		{
			Each.Second = false;
			Each.Slot = TEXT("Weapon");
		}
	}
	Save();
	return true;
}

bool UAshenGame::WearForTest(FName Slot_, const FString& Base)
{
#if UE_BUILD_SHIPPING
	return false;
#else
	TArray<FName> Names;
	TArray<FAshenItemBaseRow> Bases;
	AshenData::Rows(TEXT("DT_ItemBases"), Names, Bases);
	for (const FAshenItemBaseRow& Row : Bases)
	{
		if (Row.Slot != Slot_ || (Base.IsEmpty() ? Row.HeroClass != Hero().HeroClass : Row.ItemName != Base))
		{
			continue;
		}
		FAshenItem Item;
		Item.Name = Row.ItemName;
		Item.Base = Row.ItemName;
		Item.Slot = Row.Slot;
		Item.Price = 1;
		if (Item.Slot == TEXT("Weapon"))
		{
			Item.Model = ModelFor(Row.ItemName);
		}
		else
		{
			Item.Class = Hero().HeroClass;
		}
		Hero().Bag.Insert(Item, 0);
		return Equip(0);
	}
	return false;
#endif
}

bool UAshenGame::Unequip(int32 WornIndex)
{
	FAshenCharacter& Who = Hero();
	// The weapon can only be swapped: there is no fighting bare-handed yet.
	if (!Who.Worn.IsValidIndex(WornIndex) || Who.Worn[WornIndex].Slot == TEXT("Weapon") || Who.Bag.Num() >= BagSpace())
	{
		return false;
	}
	Who.Bag.Add(Who.Worn[WornIndex]);
	if (Who.Bag.Last().Second)
	{
		Who.Bag.Last().Second = false;
		Who.Bag.Last().Slot = TEXT("Weapon");
	}
	Who.Worn.RemoveAt(WornIndex);
	Save();
	return true;
}

bool UAshenGame::Sell(int32 BagIndex)
{
	FAshenCharacter& Who = Hero();
	if (!Who.Bag.IsValidIndex(BagIndex) || Who.Bag[BagIndex].Locked)
	{
		return false;
	}
	Who.Gold += FMath::Max(1, Who.Bag[BagIndex].Price / 4);
	Who.Bag.RemoveAt(BagIndex);
	Save();
	return true;
}

bool UAshenGame::Discard(int32 BagIndex)
{
	FAshenCharacter& Who = Hero();
	if (!Who.Bag.IsValidIndex(BagIndex) || Who.Bag[BagIndex].Locked)
	{
		return false;
	}
	Who.Bag.RemoveAt(BagIndex);
	Save();
	return true;
}

void UAshenGame::SortBag()
{
	auto Order = [](FName Kind)
	{
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(SlotOrder); ++Index)
		{
			if (Kind == SlotOrder[Index])
			{
				return Index;
			}
		}
		return static_cast<int32>(UE_ARRAY_COUNT(SlotOrder));
	};
	Hero().Bag.StableSort([&Order](const FAshenItem& A, const FAshenItem& B)
	{
		return Order(A.Slot) != Order(B.Slot) ? Order(A.Slot) < Order(B.Slot) : A.Rarity > B.Rarity;
	});
	Save();
}

bool UAshenGame::Deposit(int32 BagIndex)
{
	FAshenCharacter& Who = Hero();
	// A guest is never saved, so nothing of theirs may go into the shared stash.
	if (Slot == INDEX_NONE || !Who.Bag.IsValidIndex(BagIndex) || Data->Stash.Num() >= StashSize)
	{
		return false;
	}
	Data->Stash.Add(Who.Bag[BagIndex]);
	Who.Bag.RemoveAt(BagIndex);
	Save();
	return true;
}

bool UAshenGame::Withdraw(int32 StashIndex)
{
	FAshenCharacter& Who = Hero();
	if (Slot == INDEX_NONE || !Data->Stash.IsValidIndex(StashIndex) || Who.Bag.Num() >= BagSpace())
	{
		return false;
	}
	Who.Bag.Add(Data->Stash[StashIndex]);
	Data->Stash.RemoveAt(StashIndex);
	Save();
	return true;
}

void UAshenGame::Restock()
{
	Stock.Reset();
	GuildGearRank = INDEX_NONE;
	// A piece for every slot, and now and then something finer to save up for.
	for (const TCHAR* Each : { TEXT("Weapon"), TEXT("Offhand"), TEXT("Helm"), TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet"), TEXT("Ring"), TEXT("Amulet"), TEXT("Cape") })
	{
		for (int32 Try = 0; Try < 60; ++Try)
		{
			const FAshenItem Item = MakeItem(Hero().DeepestFloor, false, true, FMath::FRand() < 0.35f ? 1 : 0);
			if (Item.Slot == Each)
			{
				Stock.Add(Item);
				break;
			}
		}
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FAshenItem Item = MakeItem(Hero().DeepestFloor + 1, false, true, 2);
		Item.Price *= 2;
		Stock.Insert(Item, 0);
	}
}

bool UAshenGame::BuyStock(int32 Index)
{
	FAshenCharacter& Who = Hero();
	if (!Stock.IsValidIndex(Index) || Who.Gold < Stock[Index].Price || Who.Bag.Num() >= BagSpace())
	{
		return false;
	}
	Who.Gold -= Stock[Index].Price;
	Who.Bag.Add(Stock[Index]);
	Stock.RemoveAt(Index);
	Save();
	return true;
}

FName UAshenGame::Special()
{
	// One thing on the shelf goes cheap, and it is another each time you come home from the deep.
	static const TCHAR* Shelf[] = { TEXT("hp"), TEXT("mp"), TEXT("hp2"), TEXT("sp"), TEXT("mp2"), TEXT("ar"), TEXT("hp3"), TEXT("fu"), TEXT("mp3"), TEXT("rg"), TEXT("rs") };
	return FName(Shelf[(Hero().Kills / 20 + Hero().DeepestFloor * 3) % UE_ARRAY_COUNT(Shelf)]);
}

int32 UAshenGame::PotionPrice(FName Potion)
{
	const int32 Price = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Potion).Price;
	return Potion == Special() ? FMath::RoundToInt(Price * 0.75f) : Price;
}

bool UAshenGame::BuyPotion(FName Potion)
{
	FAshenCharacter& Who = Hero();
	const int32 Price = PotionPrice(Potion);
	if (Price <= 0 || Who.Gold < Price)
	{
		return false;
	}
	Who.Gold -= Price;
	Who.Potions.FindOrAdd(Potion) += 1;
	Save();
	return true;
}

float UAshenGame::DrinkPotion(const FString& Kind)
{
	for (const TCHAR* Suffix : { TEXT("0"), TEXT(""), TEXT("2"), TEXT("3") })
	{
		const FName Potion(*(Kind + Suffix));
		int32* Count = Hero().Potions.Find(Potion);
		if (Count && *Count > 0)
		{
			--*Count;
			Save();
			return Strength(Potion);
		}
	}
	return 0.f;
}

int32 UAshenGame::PotionCount(const FString& Kind)
{
	int32 Total = 0;
	for (const TCHAR* Suffix : { TEXT("0"), TEXT(""), TEXT("2"), TEXT("3") })
	{
		Total += Hero().Potions.FindRef(FName(*(Kind + Suffix)));
	}
	return Total;
}

FString UAshenGame::Reward(int32 Floor, bool bBoss, FName Role, FName Race, bool bElite, float Lesson)
{
	FAshenCharacter& Who = Hero();
	const int32 Gold = FMath::RoundToInt((bBoss ? 150.f : FMath::FRandRange(8.f, 16.f) * (bElite ? 3.f : 1.f)) * (1.f + 0.25f * (Floor - 1)));
	Who.Gold += Gold;
	++Who.Kills;
	++Who.Slain.FindOrAdd(Race);
	if (!Role.IsNone())
	{
		++Who.Slain.FindOrAdd(FName(*(Race.ToString() + TEXT(":") + Role.ToString())));
	}
	FString Message = FString::Printf(TEXT("+%d Cinders"), Gold);
	// The web game's worth of each kind of monster.
	const int32 Worth = (bBoss ? 80 : Role == TEXT("brute") ? 14 : Role == TEXT("cleric") ? 12 : Role == TEXT("mage") ? 10
		: Role == TEXT("archer") ? 8 : 6) * (bElite ? 3 : 1);
	const int32 Guild = GuildRank();
	if (Earn(Floor, FMath::CeilToInt(Worth * (bBoss ? 1.f : Lesson) * (Guild >= 6 ? 1.15f : Guild >= 4 ? 1.1f : Guild >= 1 ? 1.05f : 1.f))) > 0)
	{
		Message += FString::Printf(TEXT("   LEVEL UP!  Level %d, a skill point to spend"), Who.Level);
	}

	// What the monster was made of, finer the deeper it lived.
	struct FLeaves { const TCHAR* Race; const TCHAR* Part; const TCHAR* Element; };
	static const FLeaves Leaves[] = { { TEXT("goblin"), TEXT("hide"), TEXT("Nature") }, { TEXT("skeleton"), TEXT("bone"), TEXT("Death") }, { TEXT("orc"), TEXT("tusk"), TEXT("Fire") },
		{ TEXT("wraith"), TEXT("ecto"), TEXT("Shadow") }, { TEXT("wolf"), TEXT("pelt"), TEXT("Wind") }, { TEXT("spider"), TEXT("silk"), TEXT("Nature") }, { TEXT("bat"), TEXT("wing"), TEXT("Wind") },
		{ TEXT("slime"), TEXT("gel"), TEXT("Water") }, { TEXT("cultist"), TEXT("sigil"), TEXT("Shadow") }, { TEXT("golem"), TEXT("rune"), TEXT("Earth") }, { TEXT("gobtaur"), TEXT("hide"), TEXT("Wind") },
		{ TEXT("dragon"), TEXT("dsc"), TEXT("Fire") }, { TEXT("bear"), TEXT("pelt"), TEXT("Earth") }, { TEXT("crab"), TEXT("iron"), TEXT("Water") }, { TEXT("imp"), TEXT("sigil"), TEXT("Fire") },
		{ TEXT("minotaur"), TEXT("tusk"), TEXT("Earth") }, { TEXT("croc"), TEXT("hide"), TEXT("Water") } };
	auto Drop = [this, &Message](FName Key, int32 Count)
	{
		Gain(Key, Count);
		if (const FAshenMaterial* Material = MaterialOf(Key))
		{
			Message += FString::Printf(TEXT("   +%d %s"), Count, Material->Name);
		}
	};
	for (const FLeaves& Each : Leaves)
	{
		if (Race != Each.Race)
		{
			continue;
		}
		if (bBoss || bElite || FMath::FRand() < 0.55f)
		{
			const TCHAR* Finer = Floor >= 20 && FMath::FRand() < 0.6f ? TEXT("3") : Floor >= 8 && FMath::FRand() < 0.6f ? TEXT("2") : TEXT("");
			const bool bScale = FString(Each.Part) == TEXT("dsc");
			Drop(FName(*(FString(Each.Part) + (bScale ? TEXT("") : Finer))), bBoss ? 4 : bElite ? 2 : 1);
		}
		if (FMath::FRand() < (bBoss ? 1.f : bElite ? 0.7f : Guild >= 5 ? 0.3f : 0.22f))
		{
			Drop(MoteOf(Each.Element), bBoss ? FMath::RandRange(4, 7) : bElite ? 2 : 1);
		}
	}
	if (bBoss)
	{
		Drop(TEXT("core"), Floor % 10 == 0 ? 2 : 1);
	}
	else if (bElite && FMath::FRand() < 0.6f)
	{
		Drop(TEXT("ess"), 1);
	}

	if (bBoss || bElite || FMath::FRand() < 0.25f)
	{
		if (Who.Bag.Num() < BagSpace())
		{
			// Whole sets turn up now and then, most of all on the deeper guardians.
			const bool bSet = FMath::FRand() < (bBoss ? (Floor >= 5 ? 0.2f : 0.08f) : bElite ? 0.05f : 0.005f);
			const FAshenItem Item = bSet ? MakeSetPiece(Floor) : MakeItem(Floor, bBoss);
			Note(Item);
			Who.Bag.Add(Item);
			Message += TEXT("   Found: ") + Item.Describe();
		}
		else
		{
			Message += TEXT("   Your bag is full");
		}
	}
	// The companion learns from every fight, faster while it is behind its master.
	if (!CompanionKind().IsNone())
	{
		Who.PetExperience += FMath::RoundToInt(Worth * (1.f + Floor * 0.25f) * (1.f + 0.15f * FMath::Max(0, Who.Level - Who.PetLevel)) * (1.f + 0.1f * TaughtOf(CompanionKind(), TEXT("xp"))));
		while (Who.PetLevel < Who.Level && Who.PetExperience >= ExperienceFor(Who.PetLevel))
		{
			Who.PetExperience -= ExperienceFor(Who.PetLevel);
			++Who.PetLevel;
			Message += FString::Printf(TEXT("   Your companion is level %d"), Who.PetLevel);
		}
		Message += School(Worth * (1.f + Floor * 0.25f));
		Message += FindManual(bBoss, bElite);
	}
	for (const FString& News : { QuestNews(TEXT("kill"), Race), bElite ? QuestNews(TEXT("elite"), Race) : FString(), bBoss ? QuestNews(TEXT("boss"), Race) : FString() })
	{
		Message += News.IsEmpty() ? FString() : TEXT("   ") + News;
	}
	Save();
	return Message;
}

void UAshenGame::ReachFloor(int32 Floor)
{
	if (Floor > Hero().DeepestFloor)
	{
		Hero().DeepestFloor = Floor;
		Save();
	}
}

int32 UAshenGame::PayForDeath()
{
	const int32 Lost = Hero().Gold / 10;
	Hero().Gold -= Lost;
	Save();
	return Lost;
}
