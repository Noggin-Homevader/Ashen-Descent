#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "AshenData.generated.h"

/*
 * Row types of the Data Tables in /Game/AshenDescent/Data.
 *
 * The "Game" rows drive the Unreal game. The others hold the web game's data, extracted from its index.html,
 * for the steps that will build classes, monsters and loot; Extra is the web game's whole record as JSON.
 */

// ---------- Rows the game reads ----------

/** DT_GameWeapons. The row name picks the stand-in model: Longsword, Greataxe, Daggers or Spear. */
USTRUCT(BlueprintType)
struct FAshenWeaponRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") FString DisplayName = TEXT("Longsword");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Damage = 1.f;
	/** Play rate of the swing animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Speed = 1.f;
	/** How far from the hero a swing hits, in centimetres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Reach = 210.f;
	/** Half angle of the swing, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Arc = 70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Knockback = 250.f;
	/** Speed of the shot a staff or wand fires, in cm/s; zero for a blade. Reach is then how far it flies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float ShotSpeed = 0.f;
	/** No room for a shield. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") bool TwoHanded = false;
	/** Share of the damage a block with the weapon alone stops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float BlockedShare = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") FString BlockAnimation = TEXT("A_BlockWeapon");
	/** One animation per hit of the combo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") TArray<FString> SwingAnimations;
};

/** DT_GameSkills. The rows are keys 1-5 in order; the row name says what the skill does. */
USTRUCT(BlueprintType)
struct FAshenKitSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float ManaCost = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Cooldown = 1.f;
	/** Damage dealt, health healed or damage absorbed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Power = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Duration = 0.f;
	/** Seconds between hits of a lingering skill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Interval = 0.f;
	/** How far in front of the hero it lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Range = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Knockback = 0.f;
};

/** DT_GameCombatants: the rows Hero, Skeleton and BoneLord. */
USTRUCT(BlueprintType)
struct FAshenCombatantRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combatant") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combatant") float Health = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hero") float Mana = 100.f;
	/** Share of the damage a block with a shield stops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hero") float ShieldBlockedShare = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") int32 PerRoom = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") float SlamDamage = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") float SlamRadius = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") float SlamWindUp = 1.2f;
	/** Seconds between slams in each of the three phases. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FVector SlamInterval = FVector(6.f, 4.5f, 3.f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") int32 MinionsPerPhase = 2;
};

// ---------- The web game's data ----------

USTRUCT(BlueprintType)
struct FAshenSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Element;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Kind;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Cooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float ManaCost = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Duration = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Category;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString HeroClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Extra;
};

USTRUCT(BlueprintType)
struct FAshenClassRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class") float Health = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class") float Mana = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Class") TArray<FName> Skills;
};

USTRUCT(BlueprintType)
struct FAshenSubclassRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") FName HeroClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") TArray<FString> Elements;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") TMap<FName, float> StatModifiers;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") TArray<FName> Skills;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Subclass") FString Extra;
};

/** DT_Paths: the subclasses of the current web game, each with its own skill tree. */
USTRUCT(BlueprintType)
struct FAshenPathRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") FName HeroClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") FString Role;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") TArray<FString> Elements;
	/** The two attributes its third tab is built on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") TArray<FString> Recommended;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") float Health = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Path") float Armor = 0.f;
};

/** DT_SkillTree: one skill. Three tabs (m, s, d) of two columns; each needs the one above it. */
USTRUCT(BlueprintType)
struct FAshenTreeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FName Path;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Tab;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") int32 Column = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") int32 Tier = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Element;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Stat;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Description;
	/** How it behaves: arc, nova, proj, zone, heal, buff and so on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Kind;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") FString Summon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Mana = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Cooldown = 1.f;
	/** Damage, in weapon blows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Power = 0.f;
	/** In the web game's units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") float Duration = 0.f;
	/** The other numbers of its kind, under the web game's short names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") TMap<FName, float> Numbers;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill") TMap<FName, float> Buffs;
};

USTRUCT(BlueprintType)
struct FAshenMonsterRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") float Health = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") float Speed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") float DamageScale = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") float AttackRate = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString Element;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString Weapon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString Colour;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monster") FString Extra;
};

USTRUCT(BlueprintType)
struct FAshenMonsterRoleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Health = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Speed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Damage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Radius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Range = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Role") float Experience = 0.f;
};

USTRUCT(BlueprintType)
struct FAshenBossRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FName Race;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FString Title;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FString Weapon;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") TArray<FName> Skills;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") TArray<FName> Minions;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") float HealthMultiplier = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FString Colour;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss") FString Extra;
};

USTRUCT(BlueprintType)
struct FAshenItemBaseRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FName HeroClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FName Slot;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString ItemName;
};

USTRUCT(BlueprintType)
struct FAshenLegendaryRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString BaseItem;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString HeroClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") TArray<FName> Stats;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item") FString Extra;
};

USTRUCT(BlueprintType)
struct FAshenSetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set") FString HeroClass;
	/** Pieces and set bonuses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Set") FString Extra;
};

USTRUCT(BlueprintType)
struct FAshenShopItemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop") int32 Price = 0;
};

USTRUCT(BlueprintType)
struct FAshenMaterialRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Material") int32 Value = 0;
};

USTRUCT(BlueprintType)
struct FAshenRaceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") TMap<FName, FString> RoleNames;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") FString Colour;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") float HealthMod = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") float DamageMod = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") float SpeedMod = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race") float Size = 1.f;
};

USTRUCT(BlueprintType)
struct FAshenFloorRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") TArray<FName> Races;
};

USTRUCT(BlueprintType)
struct FAshenTownRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Subtitle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Story;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Stone;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Ground;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Roof;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Timber;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Banner;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Lamp;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Fire;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString Merchant;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Town") FString ShopName;
};

USTRUCT(BlueprintType)
struct FAshenPetRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FName Monster;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pet") FString Style;
};

namespace AshenData
{
	inline const UDataTable* Table(const TCHAR* Name)
	{
		const UDataTable* Loaded = LoadObject<UDataTable>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Data/%s.%s"), Name, Name));
		if (!Loaded)
		{
			UE_LOG(LogTemp, Error, TEXT("Ashen: Data Table %s is missing"), Name);
		}
		return Loaded;
	}

	/** A copy of one row, or the row type's defaults when the table or row is missing. */
	template <typename RowType>
	RowType Row(const TCHAR* TableName, FName RowName)
	{
		const UDataTable* Data = Table(TableName);
		const RowType* Found = Data ? Data->FindRow<RowType>(RowName, TEXT("Ashen")) : nullptr;
		return Found ? *Found : RowType();
	}

	/** All rows in table order, with their names. */
	template <typename RowType>
	void Rows(const TCHAR* TableName, TArray<FName>& OutNames, TArray<RowType>& OutRows)
	{
		OutNames.Reset();
		OutRows.Reset();
		if (const UDataTable* Data = Table(TableName))
		{
			for (const FName& Name : Data->GetRowNames())
			{
				if (const RowType* Found = Data->FindRow<RowType>(Name, TEXT("Ashen")))
				{
					OutNames.Add(Name);
					OutRows.Add(*Found);
				}
			}
		}
	}
}
