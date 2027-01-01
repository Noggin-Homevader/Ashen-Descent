#pragma once

#include "CoreMinimal.h"
#include "AshenData.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AshenSave.generated.h"

/** A piece of gear. */
USTRUCT(BlueprintType)
struct FAshenItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Item") FString Name;
	/** Weapon, Offhand, Helm, Armor, Shoulder, Hands, Legs, Feet, Ring, Amulet or Cape. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Slot;
	/** The kind of thing it is, such as Greatsword; a legendary keeps its own name in Name. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FString Base;
	/** The class it was made for; none for a weapon any class may hold. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Class;
	/** For weapons, which of the game's four weapons it is held and swung as. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Model;
	/** 0 common, 1 magic, 2 rare, 3 legendary. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") int32 Rarity = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Item") int32 Price = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Damage = 0.f;  // percent
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Health = 0.f;  // points
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Mana = 0.f;    // points
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Armor = 0.f;   // percent less damage taken
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Crit = 0.f;    // percent chance of double damage
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Speed = 0.f;   // percent
	/** The floor it dropped on; salvage gives better materials from deeper pieces. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") int32 Level = 1;
	/** A locked piece cannot be sold, salvaged or thrown away. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") bool Locked = false;
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Cooldown = 0.f;  // percent less waiting between casts
	/** How many times the smith has bettered it: each adds eight hundredths to its numbers. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") int32 Enhanced = 0;
	/** Chances and shares on hit: burn, chill, pois, shock, bleed, holy and ls. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") TMap<FName, float> Effects;
	/** The crystal set in it, by element, and its grade from 1 to 5. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Crystal;
	UPROPERTY(BlueprintReadOnly, Category = "Item") int32 CrystalGrade = 0;
	/** The element bound along a weapon's edge. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Enchant;
	/** Wear: below nothing it gives no numbers until it is mended. Counted from full. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") float Worn = 0.f;
	/** The set it belongs to, by its row in DT_Sets. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Set;
	/** A raid relic: which, by its model's name, or by its set for a piece of regalia. Any class may use one. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") FName Relic;
	/** A one-handed weapon carried in the off hand: it gives three fifths of its damage, and all else. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") bool Second = false;
	/** Forged by the hero, and forged finely. */
	UPROPERTY(BlueprintReadOnly, Category = "Item") bool Forged = false;
	UPROPERTY(BlueprintReadOnly, Category = "Item") bool Fine = false;

	float Durability() const;
	bool IsBroken() const { return Worn >= Durability(); }

	FString Describe() const;
	/** Greatswords, spears and scythes leave no hand for an off-hand. */
	bool IsTwoHanded() const;
	/** Whether a hero of this class may use it at all. */
	bool UsableBy(FName HeroClass) const;
	/** "Warrior only", "Any class" and the like. */
	FString WhoCanUse() const;
	/** The slot as the player reads it. */
	FString SlotName() const;
};

/** Who the hero is, before any calling: shaped when they are made. */
USTRUCT(BlueprintType)
struct FAshenPerson
{
	GENERATED_BODY()

	/** False for heroes from before there was a choice: they look as their class does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") bool Shaped = false;
	/** One of six faces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 Face = 0;
	/** A woman's body and face, and the armour cut for it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") bool Female = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 Skin = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 Hair = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 HairColour = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 Beard = 0;
	/** Lean, even or broad. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Person") int32 Build = 1;
};

/** How the hero's scabbard is made. */
USTRUCT(BlueprintType)
struct FAshenSheath
{
	GENERATED_BODY()

	UPROPERTY() FName Body = TEXT("leather");
	UPROPERTY() FName Trim = TEXT("iron");
	/** Which of the modelled designs it is cut to. */
	UPROPERTY() int32 Design = 0;
};

/** A notice from the Quest Board. */
USTRUCT(BlueprintType)
struct FAshenQuest
{
	GENERATED_BODY()

	/** kill, elite, boss, gather, deliver, descend or rescue. */
	UPROPERTY() FName Kind;
	UPROPERTY() int32 Stars = 1;
	UPROPERTY() FString Title;
	UPROPERTY() FString Story;
	UPROPERTY() FString Goal;
	/** The race to cull, or the material to bring. */
	UPROPERTY() FName Target;
	UPROPERTY() int32 Need = 1;
	UPROPERTY() int32 Done = 0;
	UPROPERTY() int32 Floor = 0;
	UPROPERTY() int32 Gold = 0;
	UPROPERTY() int32 Experience = 0;
	UPROPERTY() int32 Standing = 0;
	UPROPERTY() TMap<FName, int32> Pays;
};

USTRUCT(BlueprintType)
struct FAshenCharacter
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Character") bool Used = false;
	UPROPERTY(BlueprintReadOnly, Category = "Character") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Character") FName HeroClass = TEXT("Warrior");
	UPROPERTY(BlueprintReadOnly, Category = "Character") FAshenPerson Person;
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 Gold = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 DeepestFloor = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Character") TArray<FAshenItem> Worn;
	UPROPERTY(BlueprintReadOnly, Category = "Character") TArray<FAshenItem> Bag;
	/** Potions carried, by their row in DT_ShopItems. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") TMap<FName, int32> Potions;
	/** The companion a Ranger has chosen, by its row in DT_Pets. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") FName Pet;
	/** 0 until the hero has been given levels and a path. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 Experience = 0;
	/** The subclass, by its row in DT_Paths. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") FName Path;
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 SkillPoints = 0;
	/** The skills learned and each one's rank, by row in DT_SkillTree. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") TMap<FName, int32> Ranks;
	/** Keys 1 to 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") TArray<FName> Bar;
	/** Crafting stock from salvage. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") TMap<FName, int32> Materials;
	/** One bit a rarity: what "salvage all" takes. Common and Magic to begin with. */
	UPROPERTY(BlueprintReadOnly, Category = "Character") int32 SalvageRules = 3;

	// The trades.
	/** Shapes learned beyond the first of each kind, as "Slot:Base". */
	UPROPERTY() TArray<FString> Patterns;
	/** How often each recipe has been forged. */
	UPROPERTY() TMap<FString, int32> Recipes;
	UPROPERTY() TArray<FName> Discoveries;
	UPROPERTY() int32 CraftLevel = 1;
	UPROPERTY() int32 CraftExperience = 0;
	/** Crystals grown and not yet set, as "Fire:3". */
	UPROPERTY() TMap<FName, int32> Crystals;
	/** Ranks of the pickaxe, the hatchet and the sickle. */
	UPROPERTY() int32 Pick = 1;
	UPROPERTY() int32 Hatchet = 1;
	UPROPERTY() int32 Sickle = 1;
	UPROPERTY() int32 Alchemy = 0;
	UPROPERTY() FAshenSheath Sheath;
	/** Each gives the bag six more places; five at most. */
	UPROPERTY() int32 Pouches = 0;
	/** Floors a hot meal still lasts. */
	UPROPERTY() int32 Meal = 0;
	/** Practice in each trade of the hands. */
	UPROPERTY() TMap<FName, int32> TradeSkill;
	/** Fish, and what the market sells for the pot. */
	UPROPERTY() TMap<FName, int32> Larder;
	UPROPERTY() TMap<FName, int32> FishBest;
	UPROPERTY() int32 Fished = 0;
	UPROPERTY() int32 Bait = 0;
	/** The dish that still warms them, and for how many floors. */
	UPROPERTY() FName Dish;
	UPROPERTY() int32 DishFloors = 0;

	// The guild.
	UPROPERTY() int32 Standing = 0;
	UPROPERTY() int32 QuestsDone = 0;
	UPROPERTY() TArray<FAshenQuest> Board;
	UPROPERTY() TArray<FAshenQuest> Quests;
	/** Kills by race, and by race and role as "goblin:mage". */
	UPROPERTY() TMap<FName, int32> Slain;
	UPROPERTY() TArray<FName> Bounties;
	/** The named ones met on ordinary floors and beaten: each is met only until it falls. */
	UPROPERTY() TArray<FName> Uniques;

	// The companion.
	UPROPERTY() FString PetName;
	UPROPERTY() int32 PetLevel = 1;
	UPROPERTY() int32 PetExperience = 0;
	UPROPERTY() int32 Bond = 0;
	UPROPERTY() int32 BondExperience = 0;
	UPROPERTY() int32 Barding = 0;
	UPROPERTY() int32 Collar = 0;
	// The raids: victories, marks carried, and fights since the last relic, by raid.
	UPROPERTY() TMap<FName, int32> RaidWins;
	/** The furthest tier of each raid that has been won. */
	UPROPERTY() TMap<FName, int32> RaidTiers;
	UPROPERTY() TMap<FName, int32> RaidMarks;
	UPROPERTY() TMap<FName, int32> RaidDry;
	/** What is sewn onto the Abomination, by place: head, arms, back, hide and legs. */
	UPROPERTY() TMap<FName, FName> Grafts;
	/** The Last Ember: every hero carries one. It is given back once, and then only the Rekindling Table can light another. */
	UPROPERTY() bool bEmber = true;
	/** What a new hero has done for the first time, one bit for each of the first steps; and whether the Ember has been spoken of. */
	UPROPERTY() int32 Lessons = 0;
	UPROPERTY() bool bEmberTold = false;
	/** The Ranger's other companions: how far each has come, and which of them is left at the Beast Pen to learn. */
	UPROPERTY() TMap<FName, int32> PetLevels;
	UPROPERTY() TMap<FName, int32> PetLearnt;
	UPROPERTY() FName Training;
	/** Training Manuals not yet read, and what each companion has been taught, as "wolf_hp". */
	UPROPERTY() TMap<FName, int32> Manuals;
	UPROPERTY() TMap<FName, int32> Taught;
};

/** Everything that is kept: three character slots and the stash they share. */
/** A fish as Ashen Descent has it: how rare, what it fetches, and how long it grows. */
struct FAshenFish { const TCHAR* Key; const TCHAR* Name; int32 Rank, Value, Least, Most; uint32 Colour; };
struct FAshenPantry { const TCHAR* Key; const TCHAR* Name; int32 Price; const TCHAR* Stall; };
struct FAshenDish { const TCHAR* Key; const TCHAR* Name; TMap<FName, int32> Needs; int32 Floors; TMap<FName, float> Gives; int32 Skill; };
struct FAshenTradeOfHands { const TCHAR* Name; const TCHAR* Does; const TCHAR* Where; uint32 Colour; };

UCLASS()
class ASHENDUNGEON_API UAshenSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() TArray<FAshenCharacter> Heroes;
	UPROPERTY() TArray<FAshenItem> Stash;
	UPROPERTY() int32 LastSlot = INDEX_NONE;
};

/** What the worn gear adds up to. */
struct FAshenTotals
{
	float Health = 0.f;
	float Mana = 0.f;
	float Damage = 0.f;
	float Armor = 0.f;
	float Crit = 0.f;
	float Speed = 0.f;
	float CooldownCut = 0.f;
	TMap<FName, float> Effects;
	/** Set bonuses: more damage of an element, more on a critical blow, mana for a kill, stronger followers. */
	TMap<FName, float> Elements;
	float CritDamage = 0.f;
	float ManaPerKill = 0.f;
	float Followers = 0.f;
};

/** Strength, Dexterity, Vitality, Energy and Luck. */
struct FAshenAttributes
{
	int32 Value[5] = { 1, 1, 1, 1, 1 };
};

/** A crafting material, as the web game names and colours it. */
struct FAshenMaterial
{
	const TCHAR* Key;
	const TCHAR* Name;
	const TCHAR* Kind;
	const TCHAR* Colour;
	/** What it adds to a forged piece, such as "dmg:.12,str:.06", and what the piece then does on hit. */
	const TCHAR* Adds;
	const TCHAR* Effect;
	const TCHAR* About;

	/** The kind without its tier, and the tier. */
	FString Sort() const;
	int32 Tier() const;
};

/** One part a forged piece is put together from. */
struct FAshenForgePart
{
	const TCHAR* Key;
	const TCHAR* Name;
	/** The sorts of material that will do, parted by commas. */
	const TCHAR* Sorts;
	int32 Count = 1;
	bool bMain = false;
	bool bExtra = false;
};

/** A named piece that only one raid gives up. */
struct FAshenRelic
{
	FName Id, Slot;
	FString Name, Base;
	/** What it is better at than others of its kind, by stat, and what is said of it. */
	TArray<int32> Better;
	FString About;
};

/** What lies on the workbench. */
struct FAshenBench
{
	FName Slot = TEXT("Weapon");
	FString Pattern;
	TMap<FName, FName> Parts;
	FName Infusion;
	FName Catalyst;
	int32 Care = 0;
};

/** Holds the account between levels, and every rule about owning, buying and storing things. */
UCLASS()
class ASHENDUNGEON_API UAshenGame : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 SlotCount = 3;
	static constexpr int32 BagSize = 24;
	/** With the pouches bought at the Trading Post. */
	int32 BagSpace() { return BagSize + 6 * Hero().Pouches; }
	int32 PouchPrice() { return 400 * (1 + Hero().Pouches) * (1 + Hero().Pouches); }
	FString BuyPouch();
	static constexpr int32 BarSize = 10;
	static constexpr int32 MaxRank = 15;
	static constexpr int32 StashSize = 60;

	static UAshenGame* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** The hero being played; an unsaved guest when no slot has a character. */
	FAshenCharacter& Hero();
	const UAshenSaveGame& Account() const { return *Data; }
	int32 CurrentSlot() const { return Slot; }
	/** Whether the player has picked a character since the game started. */
	bool HasChosen() const { return bChosen; }

	UFUNCTION(BlueprintCallable, Category = "Ashen") bool CreateHero(int32 InSlot, FName HeroClass, const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool SelectHero(int32 InSlot);
	/** Keeps the look the player gave the hero, and the calling they chose. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") void ShapeHero(const FAshenPerson& Person, FName Calling);
	UFUNCTION(BlueprintCallable, Category = "Ashen") void DeleteHero(int32 InSlot);

	FAshenTotals Totals();
	/** Health and mana without gear. */
	float BaseHealth();
	float BaseMana();

	/** A shop only stocks the hero's own class; drops are sometimes another's. */
	FAshenItem MakeItem(int32 Floor, bool bFromBoss, bool bOwnClassOnly = false, int32 OfRarity = -1);
	/** A piece of a known shape and rarity, before luck adds to it. */
	FAshenItem MakePlain(int32 Floor, int32 Rarity, FName Slot, const FString& Base, FName HeroClass);
	const FAshenItem* WornIn(FName Slot);
	/** Why the hero cannot put this on; empty if they can. */
	FString CannotEquip(const FAshenItem& Item);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Equip(int32 BagIndex);
	/** Warriors, Rogues and Spellblades may carry a second one-handed blade, axe or mace. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool CanSecond(int32 BagIndex);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool EquipSecond(int32 BagIndex);
	/** For testing: puts a plain piece on the hero, by its base name, or any of its slot. Does nothing in a released game. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool WearForTest(FName Slot_, const FString& Base);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Unequip(int32 WornIndex);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Sell(int32 BagIndex);
	/** Throws a piece from the bag away for good. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Discard(int32 BagIndex);
	/** Orders the bag by kind, then best rarity first. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") void SortBag();
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Deposit(int32 BagIndex);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool Withdraw(int32 StashIndex);

	/** The hero's companion: a Ranger's choice, a Necromancer's abomination, or none. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FName CompanionKind();
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool ChoosePet(FName Pet);
	/** Which town the hero has reached: a new one every 20 floors. */
	int32 TownIndex() { return Hero().DeepestFloor / 20; }

	/** The gear the merchant offers until the next visit. */
	TArray<FAshenItem> Stock;
	void Restock();
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool BuyStock(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool BuyPotion(FName Potion);
	/** What the Apothecary lets go at three quarters of its price just now, and what anything there costs. */
	FName Special();
	int32 PotionPrice(FName Potion);
	/** Takes the weakest potion of a kind ("hp" or "mp") and returns the share of the pool it restores. */
	float DrinkPotion(const FString& Kind);
	int32 PotionCount(const FString& Kind);

	/** Gold and perhaps gear for a kill. Returns what to tell the player. */
	/** Something just come by, for the list at the side of the screen: its picture under UI, and what to say of it. */
	struct FGot { FString Icon, Text; FLinearColor Colour = FLinearColor::White; double When = 0.0; FName Key; int32 Count = 0; };
	TArray<FGot> Got;
	void Note(const FString& Icon, const FString& Text, const FLinearColor& Colour, FName Key = NAME_None, int32 Count = 1);
	void Note(const FAshenItem& Item);

	FString Reward(int32 Floor, bool bBoss, FName Role = NAME_None, FName Race = NAME_None, bool bElite = false, float Lesson = 1.f);
	void ReachFloor(int32 Floor);
	/** Dying costs a tenth of the gold carried. */
	int32 PayForDeath();

	void Save();

	/** Works every trade once with full stores and says what came of each. For testing only: it changes the hero being played. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString TryTrades(int32 Floor);

	// The trades: AshenTrades.cpp
	static const FAshenMaterial* MaterialOf(FName Key);
	int32 Have(FName Key) { return Hero().Materials.FindRef(Key); }
	void Gain(FName Key, int32 Count);
	/** The game's own name for an item tier, from the floor it is from. */
	static int32 TierOf(int32 Level);
	static const TArray<FName>& Elements();
	static FName MoteOf(FName Element);
	/** Damage, health and so on as short words: "+4% damage, +2 health". */
	static FString Numbers(const FAshenItem& Item);
	static FString EffectName(FName Effect);

	FAshenBench Bench;
	TArray<FString> PatternsFor(FName Slot);
	bool KnowsPattern(FName Slot, const FString& Pattern);
	int32 PatternPrice();
	bool LearnPattern(FName Slot, const FString& Pattern);
	static TArray<FAshenForgePart> PartsOf(FName Slot, const FString& Pattern);
	/** Lays a slot's pattern out and fills the parts with the best the hero has. */
	void LayOut(FName Slot, const FString& Pattern);
	/** Why the piece cannot be forged as laid out; empty if it can. */
	FString BenchTrouble();
	int32 BenchFee();
	void BenchOdds(float Out[4], float& Fine);
	/** The piece as it would come out at this rarity, without luck. */
	FAshenItem BenchPiece(int32 Rarity, bool bFine);
	TArray<FName> BenchFinds();
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Forge();

	/** The Dragonforge: a legendary piece to the hero's own design, from scales, fine stock, Boss Cores and a strong crystal. */
	struct FDragonBill { int32 Scales = 0, Stock = 0, Gems = 0, Cores = 0, Gold = 0; FString Sort; };
	FDragonBill DragonBill(FName Slot);
	/** Design: 0 tank, 1 support, 2 melee, 3 ranged, 4 mage. */
	FString Dragonforge(FName Slot, int32 Design, FName Crystal);

	static int32 MostEnhanced(const FAshenItem& Item);
	int32 EnhanceGold(const FAshenItem& Item);
	TMap<FName, int32> EnhanceCost(const FAshenItem& Item);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Enhance(int32 Index, bool bWorn);
	static FAshenItem Bettered(const FAshenItem& Item);

	FString GrowCrystal(FName Element, FName Gem);
	FString SetCrystal(FName Crystal, int32 Index, bool bWorn);
	static void CrystalAdds(FName Element, int32 Grade, FAshenItem& Item, float Sign);
	FString EnchantWeapon(FName Element);

	int32 RepairCost();
	FString RepairAll();
	/** Wears the weapon, or a piece of armour picked at random. */
	void Wear(bool bWeapon);

	int32 ToolPrice(int32 Which);
	FString BetterTool(int32 Which);
	int32& ToolRank(int32 Which);

	int32 AlchemyLevel();
	FString Brew(bool bMana, int32 Quality);

	FString Dine();
	FString Rest();
	int32 DinePrice();

	/** Supplies: potions, tonics, scrolls and feathers, by their row in DT_ShopItems. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool UseSupply(FName Key);
	/** Supplies used in the bag that the hero's body has yet to feel. */
	TArray<FName> Used;
	/** A chance find: which strongbox, 0 to 2. */
	int32 CachePrice(int32 Which);
	FString OpenCache(int32 Which);
	FString Dice(int32 Bet);
	int32 CacheCount[3] = { 0, 0, 0 };

	FString MakeSheath(FName Body, FName Trim, int32 Design);
	int32 SheathPrice(FName Body, FName Trim, int32 Design);

	// The guild: AshenGuild.cpp
	struct FRankName { const TCHAR* Name; int32 Needs; const TCHAR* Colour; const TCHAR* Perks; };
	static const TArray<FRankName>& GuildRanks();
	int32 GuildRank();
	int32 QuestPlaces() { return 3 + GuildRank() / 2; }
	/** Posts new notices, for every visit to town. */
	void PostQuests();
	FString AcceptQuest(int32 Index);
	FString LeaveQuest(int32 Index);
	int32 QuestProgress(const FAshenQuest& Quest);
	bool QuestDone(const FAshenQuest& Quest) { return QuestProgress(Quest) >= Quest.Need; }
	FString HandIn(int32 Index);
	/** Something happened that a quest may be waiting for. Returns what to tell the player. */
	FString QuestNews(FName Kind, FName What, int32 Count = 1);
	struct FGuildWare { FName Key; int32 Price = 0; int32 Rank = 0; };
	TArray<FGuildWare> GuildStore();
	/** The guild's own armoury: more pieces and better ones the higher the rank, and cheaper. New after every return from the deep. */
	TArray<FAshenItem> GuildGear;
	int32 GuildGearRank = INDEX_NONE;
	void StockGuild();
	int32 GuildPrice(const FAshenItem& Item);
	bool BuyGuildGear(int32 Index);
	/** Potions and the like that a rank may buy there. */
	TArray<FName> GuildSupplies();
	FString BuyWare(FName Key, int32 Count);
	/** Bestiary entries: a race, or a race and role. How many kills master it. */
	static int32 MasteredAt(FName Entry);
	FString ClaimBounty(FName Entry);

	// The companion
	struct FPetGear { const TCHAR* Name; int32 Level; int32 Price; float Health; float Damage; float Armor; };
	static const TArray<FPetGear>& PetGear(bool bCollar);
	struct FGraft { const TCHAR* Key; const TCHAR* Place; const TCHAR* Name; const TCHAR* Needs; const TCHAR* About; float Damage; float Speed; float Armor; float Health; float Mend = 0.f; };
	static const TArray<FGraft>& Grafts();
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString SewGraft(FName Key);
	/** The share of its health the Abomination knits back every second. */
	float PetMend();

	// The Beast Pen's school: AshenEmber.cpp
	struct FManual { const TCHAR* Key; const TCHAR* Name; const TCHAR* Gives; };
	static const TArray<FManual>& ManualKinds();
	static constexpr int32 MostTaught = 5;
	int32 TaughtOf(FName Pet, const TCHAR* Manual);
	UFUNCTION(BlueprintCallable, Category = "Ashen") int32 LevelOf(FName Pet);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString ReadManual(FName Manual);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Train(FName Pet);
	/** A fight teaches the one at school half of what the other learns. Returns what to tell the player. */
	FString School(float Worth);
	FString FindManual(bool bBoss, bool bElite);

	// The Last Ember
	struct FEmberNeed { FName Key; FString Name; int32 Have = 0, Need = 0; };
	/** Whether this town's apothecary keeps a Rekindling Table: the fourth town's, and every other one after. */
	static bool EmberTown(int32 Town) { return Town >= 3 && (Town - 3) % 2 == 0; }
	TArray<FEmberNeed> EmberBill();
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString LightEmber();
	/** Burns it out in the hero's place. False if there is none to burn. */
	bool BurnEmber();

	/** For testing: gives what is asked for ("ember", "dark", "manuals", "new") and says how things stand. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString TryEmber(const FString& What);

	// The first steps
	struct FLesson { const TCHAR* Title; const TCHAR* Goal; const TCHAR* Key; };
	static const TArray<FLesson>& FirstSteps();
	/** Which step a new hero is on; none when there are no more, or for a hero who knows the way. */
	int32 StepNow();
	/** Something was done for the first time. True if it was the step they were on. */
	bool StepDone(int32 Step);
	FString FeedPet(FName Food);
	FString BuyPetGear(bool bCollar);
	/** How much harder the companion hits, how much more it stands, and how much faster it goes: all 1 to begin with. */
	void PetPower(float& Damage, float& Health, float& Speed);

	FAshenItem MakeSetPiece(int32 Floor);
	/** One named piece of a set. */
	FAshenItem MakePieceOf(FName Set, const FString& Slot, int32 Floor);

	// The raids: AshenRaidSpoils.cpp
	static constexpr int32 RelicPrice = 6;
	static TArray<FAshenRelic> RelicsOf(FName Raid);
	FAshenItem MakeRelic(FName Id, int32 Floor);
	/** Whether the hero has been deep enough to be shown the way. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") bool RaidOpen(FName Raid);
	/** How deep a raid counts as, for this hero. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") int32 RaidFloor(FName Raid);
	/** Everything a victory pays. Returns what to tell the player. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString RaidSpoils(FName Raid, int32 Tier, int32 Floor);
	/** The furthest tier won; the next one is open. */
	UFUNCTION(BlueprintPure, Category = "Ashen") int32 RaidTierWon(FName Raid);
	/** What a Guardian leaves: most the first time it falls. */
	FString GuardianSpoils(int32 Floor);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString BuyRelic(FName Raid, FName Id);
	/** Makes a piece better at one thing: 0 damage, 1 health, 2 mana, 3 armour, 4 crit, 5 speed. */
	static void Hone(FAshenItem& Item, int32 Stat, float Quality);
	void AddSets(FAshenTotals& Sum);
	/** What wearing pieces of a set adds: lines for the item's card. */
	TArray<FString> SetLines(FName Set);

	// Bag
	/** How much a piece is worth wearing, by the web game's weights. */
	static float Score(const FAshenItem& Item);
	/** The worn piece that wearing this would push out: none while a slot is free. */
	const FAshenItem* Displaced(const FAshenItem& Item);
	bool IsUpgrade(const FAshenItem& Item);
	/** Puts on everything in the bag that is better; returns how many. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	int32 EquipBest();
	void ToggleLock(int32 BagIndex, bool bWorn);
	void ToggleSalvageRule(int32 Rarity);
	/** Whether this piece may be broken down here; legendaries only in town. */
	bool CanSalvage(const FAshenItem& Item, bool bInTown) const;
	/** What a piece would break down into. */
	TMap<FName, int32> SalvageYield(const FAshenItem& Item);
	/** Breaks the pieces down and says what came of it. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	FString Salvage(const TArray<int32>& BagIndices, bool bInTown);
	/** The bag places "salvage all" would take. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	TArray<int32> SalvageAllPicks(bool bInTown);
	static const TArray<FAshenMaterial>& Materials();

	// The trades of the hands: logging, mining, herbs, fishing and cooking.
	static const TArray<FAshenFish>& FishKinds();
	static const TArray<FAshenPantry>& PantryKinds();
	static const TArray<FAshenDish>& Dishes();
	static const TArray<FAshenTradeOfHands>& Trades();
	UFUNCTION(BlueprintCallable, Category = "Ashen") int32 TradeLevel(FName Trade);
	float TradeProgress(FName Trade);
	/** Practice makes better. Says so when a level is reached. */
	FString Practise(FName Trade, int32 Much);
	int32 Larder(FName Key);
	static FString LarderName(FName Key);
	/** What takes the hook, and what comes of landing it. */
	UFUNCTION(BlueprintCallable, Category = "Ashen") FName Bite(bool bRich);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Land(FName Fish);
	int32 FishPrice(FName Key);
	FString SellFish(FName Key);
	int32 PantryPrice(FName Key);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString BuyPantry(FName Key);
	static FString DishSays(const FAshenDish& Dish);
	FString CookTrouble(const FAshenDish& Dish);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString Cook(FName Dish);
	/** What the last dish still gives of a thing. */
	float DishGives(FName What);
	FString RefineTrouble(FName Key);
	/** Monster parts can be sold by the handful: what one is worth, and how many to let go (none for all). */
	static int32 StuffPrice(FName Key);
	UFUNCTION(BlueprintCallable, Category = "Ashen") FString SellStuff(FName Key, int32 Count);
	int32 RefinePrice(FName Key);
	FString Refine(FName Key);

	// Levels and skills
	/** Gives a hero from before levels their level, path and first skills. */
	void Grow(FAshenCharacter& Who);
	static int32 ExperienceFor(int32 Level);
	FAshenAttributes Attributes();
	FAshenPathRow Path();
	/** Changing path gives every point back. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void SetPath(FName PathName);
	int32 Rank(FName Skill);
	/** The level a skill of this tab and tier asks for. */
	static int32 LevelFor(const FString& Tab, int32 Tier);
	/** Why the skill cannot be learned or raised; empty if it can. */
	FString CannotLearn(FName Skill);
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	bool Learn(FName Skill);
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void Respec();
	/** Puts a learned skill on the bar, or takes it off. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void ToggleBar(FName Skill);
	/** Puts a learned skill on one key; whatever was there goes where it came from. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	bool PutOnBar(FName Skill, int32 Place);
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	void ClearBar(int32 Place);
	/** The first key with nothing on it, if there is one. */
	int32 FreePlace();
	/** Experience for a kill; returns the levels gained. */
	UFUNCTION(BlueprintCallable, Category = "Ashen")
	int32 Earn(int32 Floor, int32 Base);

private:
	/** The skills of one path, by row name, with the row above each. */
	TMap<FName, FAshenTreeRow> Tree;
public:
	const TMap<FName, FAshenTreeRow>& SkillTree();
private:
	UPROPERTY() TObjectPtr<UAshenSaveGame> Data;
	UPROPERTY() FAshenCharacter Guest;
	int32 Slot = INDEX_NONE;
	bool bChosen = false;
};
