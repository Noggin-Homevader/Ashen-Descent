#include "AshenSave.h"
#include "AshenStyle.h"
#include "AshenMeter.h"

#include "AshenTrade.h"
#include "AshenData.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// The town's trades, by Ashen Descent's rules: the forge, the smith's and the arcanist's benches, the cauldron, the
// gathering tools, the tavern and the fortune teller. Its numbers are brought down to this hero's smaller scale.

namespace
{
	/** Reads "dmg:.12,str:.06". */
	void ReadPairs(const FString& Text, TFunctionRef<void(FName, float)> Take)
	{
		TArray<FString> Pairs;
		Text.ParseIntoArray(Pairs, TEXT(","));
		for (const FString& Pair : Pairs)
		{
			FString Key, Value;
			if (Pair.Split(TEXT(":"), &Key, &Value))
			{
				Take(FName(*Key.TrimStartAndEnd()), FCString::Atof(*Value));
			}
		}
	}

	/** What a share of one of Ashen Descent's numbers is worth on an item here. */
	void AddShare(FAshenItem& Item, FName Stat, float Share, float Deep)
	{
		// Shares of a hundred grow gently with depth.
		const bool bHundreds = Stat == TEXT("arm") || Stat == TEXT("blk") || Stat == TEXT("crit") || Stat == TEXT("lck") || Stat == TEXT("dex") || Stat == TEXT("spd") || Stat == TEXT("cdr");
		Share *= bHundreds ? FMath::Sqrt(Deep) : Deep;
		// A forged piece is to be a step above what drops, not three.
		Share *= Stat == TEXT("arm") || Stat == TEXT("blk") ? 0.4f : 0.55f;
		if (Stat == TEXT("dmg")) Item.Damage += Share * 26.f;
		else if (Stat == TEXT("str")) Item.Damage += Share * 20.f;
		else if (Stat == TEXT("hp")) Item.Health += Share * 2.4f;
		else if (Stat == TEXT("vit")) Item.Health += Share * 11.f;
		else if (Stat == TEXT("mp")) Item.Mana += Share * 14.f;
		else if (Stat == TEXT("ene")) { Item.Mana += Share * 40.f; Item.Cooldown += Share * 8.f; }
		else if (Stat == TEXT("arm")) Item.Armor += Share * 14.f;
		else if (Stat == TEXT("blk")) Item.Armor += Share * 12.f;
		else if (Stat == TEXT("crit")) Item.Crit += Share * 34.f;
		else if (Stat == TEXT("lck")) Item.Crit += Share * 18.f;
		else if (Stat == TEXT("dex")) { Item.Crit += Share * 14.f; Item.Speed += Share * 10.f; }
		else if (Stat == TEXT("spd")) Item.Speed += Share * 28.f;
		else if (Stat == TEXT("cdr")) Item.Cooldown += Share * 32.f;
	}

	float MostEffect(FName Effect)
	{
		return Effect == TEXT("holy") ? 45.f : Effect == TEXT("shock") ? 25.f : Effect == TEXT("ls") ? 8.f : 30.f;
	}

	void AddEffect(FAshenItem& Item, FName Effect, float Amount)
	{
		float& Now = Item.Effects.FindOrAdd(Effect);
		Now = FMath::Min(Now + Amount, MostEffect(Effect));
		if (Now <= 0.05f)
		{
			Item.Effects.Remove(Effect);
		}
	}

	float* const StatOf(FAshenItem& Item, int32 Which)
	{
		float* All[] = { &Item.Damage, &Item.Health, &Item.Mana, &Item.Armor, &Item.Crit, &Item.Speed, &Item.Cooldown };
		return Which < UE_ARRAY_COUNT(All) ? All[Which] : nullptr;
	}

	void Scale(FAshenItem& Item, float By)
	{
		for (int32 Which = 0; float* Stat = StatOf(Item, Which); ++Which)
		{
			*Stat *= By;
		}
	}

	/** Whole numbers, except that nothing gained is rounded away. */
	void Round(FAshenItem& Item)
	{
		for (int32 Which = 0; float* Stat = StatOf(Item, Which); ++Which)
		{
			*Stat = *Stat > 0.15f ? FMath::Max(1.f, FMath::RoundToFloat(*Stat)) : 0.f;
		}
	}

	/** How strong a floor's gear is, beside the first floor's. */
	float Depth(int32 Level)
	{
		return 1.f + 0.15f * (FMath::Max(Level, 1) - 1);
	}

	struct FCare { const TCHAR* Name; float Stock, Fee, Fine, Rarer; };
	const FCare Cares[] = { { TEXT("Standard"), 1.f, 1.f, 0.f, 0.f }, { TEXT("Careful"), 1.5f, 1.5f, 0.12f, 0.06f }, { TEXT("Meticulous"), 2.f, 2.f, 0.22f, 0.12f },
		{ TEXT("Masterwork"), 3.f, 3.f, 0.35f, 0.2f } };

	/** Named finds: combinations worth finding. */
	struct FFind { const TCHAR* Key; const TCHAR* Name; const TCHAR* Adds; const TCHAR* Effect; float Amount; };
	const FFind Finds[] = {
		{ TEXT("oath"), TEXT("Knight's Oath"), TEXT("arm:.12"), TEXT("holy"), 8.f }, { TEXT("cinder"), TEXT("Cinderheart"), TEXT("dmg:.08"), TEXT("burn"), 8.f },
		{ TEXT("night"), TEXT("Nightglass"), TEXT("crit:.05"), TEXT("ls"), 2.f }, { TEXT("frost"), TEXT("Frostbite"), TEXT("dex:.06"), TEXT("chill"), 8.f },
		{ TEXT("storm"), TEXT("Stormcaller"), TEXT("cdr:.05"), TEXT("shock"), 8.f }, { TEXT("verd"), TEXT("Verdant"), TEXT("hp:.6"), TEXT("pois"), 8.f },
		{ TEXT("argent"), TEXT("Argent Ward"), TEXT("arm:.15"), TEXT("holy"), 10.f }, { TEXT("mono"), TEXT("Monoforged"), TEXT(""), TEXT(""), 0.f } };

	FString Sum(const FString& Said, const FString& More)
	{
		return Said.IsEmpty() ? More : Said + TEXT(", ") + More;
	}
}

float FAshenItem::Durability() const
{
	float Base_ = 110.f;
	auto Has = [this](std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Base.Contains(Word))
			{
				return true;
			}
		}
		return false;
	};
	if (Slot == TEXT("Weapon"))
	{
		Base_ = Has({ TEXT("Great"), TEXT("Maul"), TEXT("Axe"), TEXT("Mace"), TEXT("Spear"), TEXT("Scythe"), TEXT("hammer"), TEXT("Halberd") }) ? 150.f
			: Has({ TEXT("Dagger"), TEXT("Wand"), TEXT("Orb"), TEXT("Kris"), TEXT("Stiletto") }) ? 90.f : 120.f;
	}
	else if (Has({ TEXT("Plate"), TEXT("Guard"), TEXT("Shield"), TEXT("Pauld"), TEXT("Sabaton"), TEXT("Gauntlet"), TEXT("Greathelm"), TEXT("Sallet") })) Base_ = 160.f;
	else if (Has({ TEXT("Mail"), TEXT("Scale"), TEXT("Brigandine") })) Base_ = 130.f;
	else if (Has({ TEXT("Robe"), TEXT("Cloth"), TEXT("Hood"), TEXT("Wrap"), TEXT("Cowl"), TEXT("Slippers") })) Base_ = 85.f;
	return Base_ * (1.f + 0.1f * Rarity);
}

FString FAshenMaterial::Sort() const
{
	FString Text(Kind);
	return Text.Len() && FChar::IsDigit(Text[Text.Len() - 1]) ? Text.LeftChop(1) : Text;
}

int32 FAshenMaterial::Tier() const
{
	const FString Text(Kind);
	return Text.Len() && FChar::IsDigit(Text[Text.Len() - 1]) ? Text[Text.Len() - 1] - TEXT('0') : 1;
}

const FAshenMaterial* UAshenGame::MaterialOf(FName Key)
{
	return Materials().FindByPredicate([Key](const FAshenMaterial& Each) { return Key == Each.Key; });
}

void UAshenGame::Gain(FName Key, int32 Count)
{
	int32& Now = Hero().Materials.FindOrAdd(Key);
	Now = FMath::Clamp(Now + Count, 0, 999);
	if (const FAshenMaterial* Of = Count > 0 ? MaterialOf(Key) : nullptr)
	{
		Note(TEXT("Stuff/") + Key.ToString(), Of->Name, FLinearColor(FColor::FromHex(Of->Colour)), Key, Count);
	}
}

void UAshenGame::Note(const FString& Icon, const FString& Text, const FLinearColor& Colour, FName Key, int32 Count)
{
	const double Now = FPlatformTime::Seconds();
	// More of the same adds to the line that is there already.
	if (FGot* Same = Key.IsNone() ? nullptr : Got.FindByPredicate([Key, Now](const FGot& Each) { return Each.Key == Key && Now - Each.When < 5.0; }))
	{
		Same->Count += Count;
		Same->When = Now;
		return;
	}
	Got.Add({ Icon, Text, Colour, Now, Key, Count });
	if (Got.Num() > 7)
	{
		Got.RemoveAt(0);
	}
}

void UAshenGame::Note(const FAshenItem& Item)
{
	static const TCHAR* Hues[] = { TEXT("D8D0C0"), TEXT("6AA8FF"), TEXT("C58CF0"), TEXT("FFB347") };
	Note(SAshenTrade::IconOf(Item), Item.Name, FLinearColor(FColor::FromHex(Hues[FMath::Clamp(Item.Rarity, 0, 3)])));
}

int32 UAshenGame::TierOf(int32 Level)
{
	return Level < 8 ? 1 : Level < 16 ? 2 : Level < 26 ? 3 : Level < 38 ? 4 : 5;
}

const TArray<FName>& UAshenGame::Elements()
{
	static const TArray<FName> All = { TEXT("Fire"), TEXT("Ice"), TEXT("Lightning"), TEXT("Nature"), TEXT("Shadow"), TEXT("Holy"), TEXT("Earth"), TEXT("Wind"), TEXT("Water"),
		TEXT("Arcane"), TEXT("Death") };
	return All;
}

FName UAshenGame::MoteOf(FName Element)
{
	static const TCHAR* Keys[] = { TEXT("m_ember"), TEXT("m_rime"), TEXT("m_storm"), TEXT("m_verdant"), TEXT("m_umbral"), TEXT("m_radiant"), TEXT("m_geo"), TEXT("m_gale"),
		TEXT("m_tide"), TEXT("m_arcane"), TEXT("m_grave") };
	const int32 Which = Elements().IndexOfByKey(Element);
	return Which == INDEX_NONE ? NAME_None : FName(Keys[Which]);
}

FString UAshenGame::EffectName(FName Effect)
{
	return Effect == TEXT("holy") ? TEXT("Holy damage against the dead") : Effect == TEXT("bleed") ? TEXT("chance to bleed") : Effect == TEXT("burn") ? TEXT("chance to burn")
		: Effect == TEXT("chill") ? TEXT("chance to chill") : Effect == TEXT("pois") ? TEXT("chance to poison") : Effect == TEXT("shock") ? TEXT("chance to shock") : TEXT("life steal");
}

FString UAshenGame::Numbers(const FAshenItem& Item)
{
	const TCHAR* Names[] = { TEXT("% damage"), TEXT(" health"), TEXT(" mana"), TEXT("% armor"), TEXT("% crit"), TEXT("% speed"), TEXT("% cooldown") };
	FAshenItem Copy = Item;
	FString Text;
	for (int32 Which = 0; const float* Stat = StatOf(Copy, Which); ++Which)
	{
		if (*Stat > 0.f)
		{
			Text = Sum(Text, FString::Printf(TEXT("+%.0f%s"), *Stat * (Which == 1 ? FAshenMeter::Told : 1.f), Names[Which]));
		}
	}
	for (const TPair<FName, float>& Each : Item.Effects)
	{
		Text = Sum(Text, FString::Printf(TEXT("%.0f%% %s"), Each.Value, *EffectName(Each.Key)));
	}
	return Text;
}

// ---- the workbench

TArray<FString> UAshenGame::PatternsFor(FName Slot_)
{
	TArray<FName> Names;
	TArray<FAshenItemBaseRow> Bases;
	AshenData::Rows(TEXT("DT_ItemBases"), Names, Bases);
	TArray<FString> Out;
	for (const FAshenItemBaseRow& Base : Bases)
	{
		if (Base.HeroClass == Hero().HeroClass && Base.Slot == Slot_ && Base.ItemName != TEXT("Cloth Shirt"))
		{
			Out.AddUnique(Base.ItemName);
		}
	}
	return Out;
}

bool UAshenGame::KnowsPattern(FName Slot_, const FString& Pattern)
{
	const TArray<FString> All = PatternsFor(Slot_);
	return (All.Num() && All[0] == Pattern) || Hero().Patterns.Contains(Slot_.ToString() + TEXT(":") + Pattern)
		|| Hero().Worn.ContainsByPredicate([&](const FAshenItem& Item) { return Item.Slot == Slot_ && Item.Base == Pattern; });
}

int32 UAshenGame::PatternPrice()
{
	return 150 + FMath::Max(Hero().Level, 1) * 35;
}

bool UAshenGame::LearnPattern(FName Slot_, const FString& Pattern)
{
	if (KnowsPattern(Slot_, Pattern) || Hero().Gold < PatternPrice())
	{
		return false;
	}
	Hero().Gold -= PatternPrice();
	Hero().Patterns.Add(Slot_.ToString() + TEXT(":") + Pattern);
	Save();
	return true;
}

TArray<FAshenForgePart> UAshenGame::PartsOf(FName Slot_, const FString& Pattern)
{
	auto Has = [&Pattern](std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Pattern.Contains(Word))
			{
				return true;
			}
		}
		return false;
	};
	const TCHAR* MetalWood = TEXT("metal,wood"), *Soft = TEXT("leather,cloth");
	if (Slot_ == TEXT("Weapon") || (Slot_ == TEXT("Offhand") && Has({ TEXT("Dagger"), TEXT("Shiv"), TEXT("Dirk") })))
	{
		if (Pattern == TEXT("Scythe"))
			return { { TEXT("blade"), TEXT("Blade"), TEXT("metal"), 4, true }, { TEXT("snath"), TEXT("Snath"), TEXT("wood"), 3 }, { TEXT("grip"), TEXT("Grips"), Soft, 2 }, { TEXT("inlay"), TEXT("Inlay"), TEXT("gem"), 1, false, true } };
		if (Has({ TEXT("Crossbow"), TEXT("Repeater") }))
			return { { TEXT("stock"), TEXT("Stock"), TEXT("wood"), 3, true }, { TEXT("prod"), TEXT("Prod"), TEXT("metal"), 3 }, { TEXT("string"), TEXT("String"), Soft, 2 }, { TEXT("inlay"), TEXT("Inlay"), TEXT("gem"), 1, false, true } };
		if (Has({ TEXT("bow"), TEXT("Bow") }))
			return { { TEXT("limbs"), TEXT("Limbs"), TEXT("wood"), 4, true }, { TEXT("string"), TEXT("String"), Soft, 2 }, { TEXT("grip"), TEXT("Grip"), Soft, 2 }, { TEXT("tips"), TEXT("Nocks"), TEXT("metal"), 1 }, { TEXT("inlay"), TEXT("Inlay"), TEXT("gem"), 1, false, true } };
		if (Has({ TEXT("Staff"), TEXT("Wand"), TEXT("Orb") }))
			return { { TEXT("shaft"), TEXT("Shaft"), TEXT("wood"), 4, true }, { TEXT("focus"), TEXT("Focus stone"), TEXT("gem"), 2 }, { TEXT("bands"), TEXT("Bands"), TEXT("metal"), 2 }, { TEXT("wrap"), TEXT("Wrap"), Soft, 1 } };
		if (Has({ TEXT("Axe"), TEXT("axe"), TEXT("Mace"), TEXT("Spear"), TEXT("hammer"), TEXT("Maul"), TEXT("Halberd") }))
			return { { TEXT("head"), TEXT("Head"), TEXT("metal"), 4, true }, { TEXT("haft"), TEXT("Haft"), MetalWood, 3 }, { TEXT("grip"), TEXT("Grip"), Soft, 2 }, { TEXT("inlay"), TEXT("Inlay"), TEXT("gem"), 1, false, true } };
		return { { TEXT("blade"), TEXT("Blade"), TEXT("metal"), 4, true }, { TEXT("guard"), TEXT("Guard"), TEXT("metal"), 2 }, { TEXT("hilt"), TEXT("Hilt"), MetalWood, 2 }, { TEXT("wrap"), TEXT("Grip wrap"), Soft, 2 }, { TEXT("pommel"), TEXT("Pommel stone"), TEXT("gem"), 1, false, true } };
	}
	if (Slot_ == TEXT("Offhand"))
	{
		if (Has({ TEXT("Quiver"), TEXT("Trap") }))
			return { { TEXT("body"), TEXT("Body"), TEXT("leather"), 3, true }, { TEXT("frame"), TEXT("Frame"), TEXT("wood"), 2 }, { TEXT("fittings"), TEXT("Fittings"), TEXT("metal"), 1 } };
		if (Has({ TEXT("Orb"), TEXT("Grimoire"), TEXT("Crystal"), TEXT("Charm") }))
			return { { TEXT("core"), TEXT("Core"), TEXT("gem"), 2, true }, { TEXT("cage"), TEXT("Cage"), TEXT("metal"), 2 }, { TEXT("veil"), TEXT("Veil"), TEXT("cloth"), 1 } };
		return { { TEXT("face"), TEXT("Face"), MetalWood, 4, true }, { TEXT("rim"), TEXT("Rim"), TEXT("metal"), 2 }, { TEXT("boss"), TEXT("Boss"), TEXT("metal,gem"), 1 }, { TEXT("strap"), TEXT("Straps"), TEXT("leather"), 1 } };
	}
	if (Slot_ == TEXT("Cape"))
		return { { TEXT("cloth"), TEXT("Cloth"), TEXT("cloth"), 3, true }, { TEXT("lining"), TEXT("Lining"), Soft, 1 }, { TEXT("clasp"), TEXT("Clasp"), TEXT("metal"), 1 }, { TEXT("trim"), TEXT("Trim"), TEXT("gem"), 1, false, true } };
	if (Slot_ == TEXT("Ring"))
		return { { TEXT("band"), TEXT("Band"), TEXT("metal"), 2, true }, { TEXT("setting"), TEXT("Setting"), TEXT("metal"), 1 }, { TEXT("stone"), TEXT("Stone"), TEXT("gem"), 1 } };
	if (Slot_ == TEXT("Amulet"))
		return { { TEXT("chain"), TEXT("Chain"), TEXT("metal"), 2, true }, { TEXT("pendant"), TEXT("Pendant"), TEXT("metal"), 1 }, { TEXT("stone"), TEXT("Stone"), TEXT("gem"), 1 } };
	const int32 Shell = Slot_ == TEXT("Armor") ? 4 : Slot_ == TEXT("Legs") || Slot_ == TEXT("Helm") ? 3 : 2;
	return { { TEXT("shell"), TEXT("Outer layer"), TEXT("metal,leather,cloth"), Shell, true }, { TEXT("lining"), TEXT("Lining"), Soft, 2 }, { TEXT("fittings"), TEXT("Rivets & buckles"), TEXT("metal"), 1 },
		{ TEXT("trim"), TEXT("Trim"), TEXT("gem,metal"), 1, false, true } };
}

void UAshenGame::LayOut(FName Slot_, const FString& Pattern)
{
	const TMap<FName, FName> Before = Bench.Slot == Slot_ ? Bench.Parts : TMap<FName, FName>();
	Bench.Slot = Slot_;
	Bench.Pattern = Pattern;
	Bench.Parts.Reset();
	for (const FAshenForgePart& Part : PartsOf(Slot_, Pattern))
	{
		TArray<FString> Sorts;
		FString(Part.Sorts).ParseIntoArray(Sorts, TEXT(","));
		const FAshenMaterial* Best = nullptr;
		if (const FName* Kept = Before.Find(Part.Key))
		{
			const FAshenMaterial* Was = MaterialOf(*Kept);
			Best = Was && Sorts.Contains(Was->Sort()) ? Was : nullptr;
		}
		if (!Best && !Part.bExtra)
		{
			for (const FAshenMaterial& Each : Materials())
			{
				if (Sorts.Contains(Each.Sort()) && Have(Each.Key) >= Part.Count && (!Best || Each.Tier() > Best->Tier()))
				{
					Best = &Each;
				}
			}
		}
		if (Best)
		{
			Bench.Parts.Add(Part.Key, Best->Key);
		}
	}
}

FString UAshenGame::BenchTrouble()
{
	if (Bench.Pattern.IsEmpty())
	{
		return TEXT("Choose a pattern");
	}
	if (!KnowsPattern(Bench.Slot, Bench.Pattern))
	{
		return TEXT("You have not learned this pattern yet");
	}
	TMap<FName, int32> Need;
	for (const FAshenForgePart& Part : PartsOf(Bench.Slot, Bench.Pattern))
	{
		const FName* Picked = Bench.Parts.Find(Part.Key);
		if (!Picked)
		{
			if (!Part.bExtra)
			{
				return FString::Printf(TEXT("Choose a material for the %s"), *FString(Part.Name).ToLower());
			}
			continue;
		}
		Need.FindOrAdd(*Picked) += Part.Count;
	}
	const float Stock_ = Cares[FMath::Clamp(Bench.Care, 0, 3)].Stock;
	for (const TPair<FName, int32>& Each : Need)
	{
		const int32 Count = FMath::CeilToInt(Each.Value * Stock_);
		if (Have(Each.Key) < Count)
		{
			return FString::Printf(TEXT("Not enough %s (%d/%d)"), MaterialOf(Each.Key)->Name, Have(Each.Key), Count);
		}
	}
	if (!Bench.Infusion.IsNone() && Have(Bench.Infusion) < 3)
	{
		return FString::Printf(TEXT("An infusion takes 3 %s (%d/3)"), MaterialOf(Bench.Infusion)->Name, Have(Bench.Infusion));
	}
	if (!Bench.Catalyst.IsNone() && Have(Bench.Catalyst) < 1)
	{
		return FString::Printf(TEXT("No %s"), MaterialOf(Bench.Catalyst)->Name);
	}
	if (Hero().Bag.Num() >= BagSpace())
	{
		return TEXT("Your bag is full");
	}
	return Hero().Gold < BenchFee() ? FString::Printf(TEXT("The work costs %d Cinders"), BenchFee()) : FString();
}

namespace
{
	/** The weighted tier of the parts, and the main part's. */
	void Tiers(const FAshenBench& Bench, float& Middle, float& Main)
	{
		float Total = 0.f, Weight = 0.f;
		Main = 1.f;
		for (const FAshenForgePart& Part : UAshenGame::PartsOf(Bench.Slot, Bench.Pattern))
		{
			const FName* Picked = Bench.Parts.Find(Part.Key);
			if (const FAshenMaterial* Material = Picked ? UAshenGame::MaterialOf(*Picked) : nullptr)
			{
				Total += Material->Tier() * Part.Count;
				Weight += Part.Count;
				Main = Part.bMain ? Material->Tier() : Main;
			}
		}
		Middle = Weight > 0.f ? Total / Weight : 1.f;
	}

	FString RecipeOf(const FAshenBench& Bench)
	{
		FString Key = Bench.Slot.ToString() + TEXT("|") + Bench.Pattern;
		for (const FAshenForgePart& Part : UAshenGame::PartsOf(Bench.Slot, Bench.Pattern))
		{
			Key += TEXT("|") + (Bench.Parts.Contains(Part.Key) ? Bench.Parts[Part.Key].ToString() : FString(TEXT("-")));
		}
		return Key;
	}

	int32 Mastery(int32 Times)
	{
		return Times >= 10 ? 3 : Times >= 6 ? 2 : Times >= 3 ? 1 : 0;
	}
}

int32 UAshenGame::BenchFee()
{
	float Middle, Main;
	Tiers(Bench, Middle, Main);
	const float Quality = FMath::Clamp(Middle * 0.6f + Main * 0.4f, 1.f, 5.f);
	return FMath::RoundToInt((18.f + FMath::Max(Hero().DeepestFloor, 1) * 12.f) * Cares[FMath::Clamp(Bench.Care, 0, 3)].Fee * (Bench.Catalyst.IsNone() ? 1.f : 1.4f) * (0.75f + 0.18f * (Quality - 1.f)));
}

void UAshenGame::BenchOdds(float Out[4], float& Fine)
{
	float Middle, Main;
	Tiers(Bench, Middle, Main);
	const int32 Known = Mastery(Hero().Recipes.FindRef(RecipeOf(Bench)));
	const FCare& Care = Cares[FMath::Clamp(Bench.Care, 0, 3)];
	float Legendary = 0.01f + 0.012f * (Middle - 1.f) + 0.01f * Known, Rare = 0.07f + 0.045f * (Middle - 1.f) + 0.03f * Known, Magic = 0.3f + 0.03f * (Middle - 1.f) + 0.02f * Known;
	float Common = FMath::Max(0.f, 1.f - Legendary - Rare - Magic);
	if (Bench.Catalyst == TEXT("dust")) { Magic += Common; Common = 0.f; }
	else if (Bench.Catalyst == TEXT("shard")) { Rare += Common + Magic; Common = Magic = 0.f; }
	else if (Bench.Catalyst == TEXT("soul") || Bench.Catalyst == TEXT("primal")) { Legendary = 1.f; Common = Magic = Rare = 0.f; }
	Rare *= 1.f + Care.Rarer;
	Legendary *= 1.f + Care.Rarer;
	Magic *= 1.f + Care.Rarer * 0.5f;
	// A practised hand, and fewer legendaries for the young.
	const float Skill = Hero().CraftLevel - 1;
	if (Legendary < 0.999f)
	{
		const float Shift = FMath::Min(Common, Skill * 0.004f);
		Common -= Shift;
		Magic += Shift * 0.45f;
		Rare += Shift * 0.45f;
		Legendary = (Legendary + Shift * 0.1f) * FMath::Clamp(0.2f + (Hero().Level - 1) * 0.8f / 29.f, 0.2f, 1.f);
	}
	const float Total = Common + Magic + Rare + Legendary;
	Out[0] = Common / Total;
	Out[1] = Magic / Total;
	Out[2] = Rare / Total;
	Out[3] = Legendary / Total;
	bool bAll = true;
	for (const FAshenForgePart& Part : PartsOf(Bench.Slot, Bench.Pattern))
	{
		bAll &= Bench.Parts.Contains(Part.Key);
	}
	Fine = FMath::Min(0.9f, 0.12f + (Middle >= Main ? 0.06f : 0.f) + Known * 0.05f + Care.Fine + (bAll ? 0.05f : 0.f)
		+ FMath::Clamp((Middle - TierOf(Hero().DeepestFloor)) * 0.05f, 0.f, 0.1f) + Skill * 0.004f);
}

TArray<FName> UAshenGame::BenchFinds()
{
	TArray<FName> Out, Used_;
	TArray<FName> Metals;
	FName Main;
	const TArray<FAshenForgePart> Parts = PartsOf(Bench.Slot, Bench.Pattern);
	for (const FAshenForgePart& Part : Parts)
	{
		if (const FName* Picked = Bench.Parts.Find(Part.Key))
		{
			Used_.Add(*Picked);
			Main = Part.bMain ? *Picked : Main;
			if (const FAshenMaterial* Material = MaterialOf(*Picked); Material && Material->Sort() == TEXT("metal"))
			{
				Metals.Add(*Picked);
			}
		}
	}
	auto Is = [this](const TCHAR* Part, const TCHAR* Material) { const FName* Picked = Bench.Parts.Find(Part); return Picked && *Picked == Material; };
	auto With = [&Used_](const TCHAR* Material) { return Used_.Contains(FName(Material)); };
	if (Is(TEXT("blade"), TEXT("iron")) && Is(TEXT("hilt"), TEXT("bronze")) && Is(TEXT("guard"), TEXT("silver")) && Is(TEXT("wrap"), TEXT("leather"))) Out.Add(TEXT("oath"));
	if (With(TEXT("emberwood")) && With(TEXT("ruby"))) Out.Add(TEXT("cinder"));
	if (With(TEXT("obsidian")) && With(TEXT("onyx"))) Out.Add(TEXT("night"));
	if (With(TEXT("sapphire")) && (Main == TEXT("steel") || Main == TEXT("mithril"))) Out.Add(TEXT("frost"));
	if (With(TEXT("copper")) && With(TEXT("topaz"))) Out.Add(TEXT("storm"));
	if (With(TEXT("emerald")) && (With(TEXT("oak")) || With(TEXT("yew")))) Out.Add(TEXT("verd"));
	if (Main == TEXT("silver") && With(TEXT("diamond")) && (Parts[0].Key == FString(TEXT("shell")) || Parts[0].Key == FString(TEXT("face")))) Out.Add(TEXT("argent"));
	if (Metals.Num() >= 2 && Metals.FindLastByPredicate([&Metals](FName Each) { return Each != Metals[0]; }) == INDEX_NONE) Out.Add(TEXT("mono"));
	return Out;
}

FAshenItem UAshenGame::BenchPiece(int32 Rarity, bool bFine)
{
	float Middle, Main;
	Tiers(Bench, Middle, Main);
	const float Quality = FMath::Clamp(Middle * 0.6f + Main * 0.4f, 1.f, 5.f);
	const int32 Floor = FMath::Max(Hero().DeepestFloor, 1) + (Middle >= TierOf(Hero().DeepestFloor) + 0.5f ? 1 : 0);
	const int32 Known = Mastery(Hero().Recipes.FindRef(RecipeOf(Bench)));
	const TArray<FName> Found = BenchFinds();

	FAshenItem Item = MakePlain(Floor, Rarity, Bench.Slot, Bench.Pattern, Hero().HeroClass);
	Scale(Item, (0.82f + 0.17f * (Quality - 1.f)) * (bFine ? 1.2f : 1.f) * (Found.Contains(TEXT("mono")) ? 1.06f : 1.f) * (1.f + 0.02f * Known) * (1.f + 0.004f * (Hero().CraftLevel - 1)));
	const float Deep = Depth(Floor);
	FName MainStuff;
	for (const FAshenForgePart& Part : PartsOf(Bench.Slot, Bench.Pattern))
	{
		const FName* Picked = Bench.Parts.Find(Part.Key);
		const FAshenMaterial* Material = Picked ? MaterialOf(*Picked) : nullptr;
		if (!Material)
		{
			continue;
		}
		MainStuff = Part.bMain ? *Picked : MainStuff;
		const float Weight = (Part.bMain ? 1.5f : Part.bExtra ? 0.8f : 1.f) * (1.f + 0.18f * (Material->Tier() - 1));
		ReadPairs(Material->Adds, [&Item, Weight, Deep](FName Stat, float Share) { AddShare(Item, Stat, Share * Weight, Deep); });
		ReadPairs(Material->Effect, [&](FName Effect, float Amount) { AddEffect(Item, Effect, Amount * (Part.bMain ? 1.2f : 1.f) * (1.f + 0.15f * (Material->Tier() - 1)) * (bFine ? 1.25f : 1.f)); });
	}
	if (const FAshenMaterial* Infused = Bench.Infusion.IsNone() ? nullptr : MaterialOf(Bench.Infusion))
	{
		const float Strong = Infused->Sort() != TEXT("part") ? 1.f : Infused->Tier() == 3 ? 2.2f : Infused->Tier() == 2 ? 1.5f : 1.f;
		ReadPairs(Infused->Adds, [&](FName Stat, float Share) { AddShare(Item, Stat, Share * Strong, Deep); });
		ReadPairs(Infused->Effect, [&](FName Effect, float Amount) { AddEffect(Item, Effect, Amount * Strong); });
	}
	FString Named;
	for (const FFind& Find : Finds)
	{
		if (Found.Contains(FName(Find.Key)))
		{
			ReadPairs(Find.Adds, [&](FName Stat, float Share) { AddShare(Item, Stat, Share, Deep); });
			if (Find.Amount > 0.f)
			{
				AddEffect(Item, Find.Effect, Find.Amount);
			}
			if (FCString::Strcmp(Find.Key, TEXT("mono")) != 0)
			{
				Named = Find.Name;
			}
		}
	}
	if (Bench.Catalyst == TEXT("primal"))
	{
		Item.Damage += 4.f * Deep;
	}
	Round(Item);
	for (TPair<FName, float>& Each : Item.Effects)
	{
		Each.Value = FMath::RoundToFloat(Each.Value * 10.f) / 10.f;
	}
	const FAshenMaterial* Main_ = MaterialOf(MainStuff);
	FString Stuff = Main_ ? FString(Main_->Name) : FString();
	int32 Space;
	if (Stuff.FindChar(TEXT(' '), Space))
	{
		Stuff.LeftInline(Space);
	}
	Item.Name = (Named.IsEmpty() ? FString() : Named + TEXT(" ")) + (Named.IsEmpty() || (Main_ && Main_->Sort() == TEXT("metal")) ? Stuff + TEXT(" ") : FString()) + Bench.Pattern + (bFine ? TEXT(" ★") : TEXT(""));
	Item.Forged = true;
	Item.Fine = bFine;
	return Item;
}

FString UAshenGame::Forge()
{
	const FString Why = BenchTrouble();
	if (!Why.IsEmpty())
	{
		return Why;
	}
	FAshenCharacter& Who = Hero();
	float Odds[4], Fine = 0.f;
	BenchOdds(Odds, Fine);
	const float Roll = FMath::FRand();
	const int32 Rarity = Roll < Odds[0] ? 0 : Roll < Odds[0] + Odds[1] ? 1 : Roll < Odds[0] + Odds[1] + Odds[2] ? 2 : 3;
	const bool bFine = FMath::FRand() < Fine;
	const FAshenItem Item = BenchPiece(Rarity, bFine);
	const FString Recipe = RecipeOf(Bench);

	Who.Gold -= BenchFee();
	TMap<FName, int32> Need;
	for (const FAshenForgePart& Part : PartsOf(Bench.Slot, Bench.Pattern))
	{
		if (const FName* Picked = Bench.Parts.Find(Part.Key))
		{
			Need.FindOrAdd(*Picked) += Part.Count;
		}
	}
	for (const TPair<FName, int32>& Each : Need)
	{
		Gain(Each.Key, -FMath::CeilToInt(Each.Value * Cares[FMath::Clamp(Bench.Care, 0, 3)].Stock));
	}
	if (!Bench.Infusion.IsNone())
	{
		Gain(Bench.Infusion, -3);
	}
	if (!Bench.Catalyst.IsNone())
	{
		Gain(Bench.Catalyst, -1);
	}
	FString Said = (bFine ? TEXT("★ High quality!  Forged ") : TEXT("Forged ")) + Item.Name;
	for (const FFind& Find : Finds)
	{
		if (BenchFinds().Contains(FName(Find.Key)) && !Who.Discoveries.Contains(FName(Find.Key)))
		{
			Who.Discoveries.Add(Find.Key);
			Said += FString(TEXT("   Discovery: ")) + Find.Name + TEXT("!");
		}
	}
	int32& Times = Who.Recipes.FindOrAdd(Recipe);
	const int32 Before = Mastery(Times);
	if (Mastery(++Times) > Before)
	{
		const TCHAR* Names[] = { TEXT("Novice"), TEXT("Journeyman"), TEXT("Expert"), TEXT("Master") };
		Said += FString::Printf(TEXT("   %s of this recipe"), Names[Mastery(Times)]);
	}
	Who.CraftExperience += FMath::RoundToInt(12.f + Item.Level * 3.f + Rarity * 12.f + (bFine ? 10.f : 0.f));
	while (Who.CraftLevel < 50 && Who.CraftExperience >= 60 + Who.CraftLevel * 30)
	{
		Who.CraftExperience -= 60 + Who.CraftLevel * 30;
		++Who.CraftLevel;
		Said += FString::Printf(TEXT("   Crafting expertise %d"), Who.CraftLevel);
	}
	Who.Bag.Add(Item);
	if (!Bench.Infusion.IsNone() && Have(Bench.Infusion) < 3)
	{
		Bench.Infusion = NAME_None;
	}
	if (!Bench.Catalyst.IsNone() && Have(Bench.Catalyst) < 1)
	{
		Bench.Catalyst = NAME_None;
	}
	Save();
	return Said;
}

// ---- the Dragonforge

UAshenGame::FDragonBill UAshenGame::DragonBill(FName Slot_)
{
	FDragonBill Bill;
	const bool bBig = Slot_ == TEXT("Armor");
	Bill.Scales = bBig ? 15 : Slot_ == TEXT("Legs") ? 12 : Slot_ == TEXT("Hands") || Slot_ == TEXT("Feet") || Slot_ == TEXT("Cape") ? 8 : 10;
	Bill.Stock = 7;
	Bill.Gems = 1;
	Bill.Cores = bBig ? 2 : 1;
	Bill.Gold = (bBig ? 3000 : 2000) + 120 * FMath::Max(Hero().DeepestFloor, 1);
	const FName Class = Hero().HeroClass;
	Bill.Sort = Slot_ == TEXT("Cape") ? TEXT("cloth") : Class == TEXT("Warrior") || Class == TEXT("Paladin") ? TEXT("metal") : Class == TEXT("Mage") || Class == TEXT("Necromancer") ? TEXT("cloth") : TEXT("leather");
	return Bill;
}

FString UAshenGame::Dragonforge(FName Slot_, int32 Design, FName Crystal)
{
	const FDragonBill Bill = DragonBill(Slot_);
	FString Element, Grade;
	if (!Crystal.ToString().Split(TEXT(":"), &Element, &Grade) || Hero().Crystals.FindRef(Crystal) < 1 || FCString::Atoi(*Grade) < 3)
	{
		return TEXT("Choose a crystal of the third grade or better to temper it");
	}
	auto Fine = [this](const FString& Sort) { int32 Held = 0; for (const FAshenMaterial& Each : Materials()) { Held += Each.Sort() == Sort && Each.Tier() >= 4 ? Have(Each.Key) : 0; } return Held; };
	auto Take = [this](const FString& Sort, int32 Left)
	{
		for (const FAshenMaterial& Each : Materials())
		{
			if (Each.Sort() == Sort && Each.Tier() >= 4 && Left > 0)
			{
				const int32 Part = FMath::Min(Left, Have(Each.Key));
				Gain(Each.Key, -Part);
				Left -= Part;
			}
		}
	};
	if (Have(TEXT("dsc")) < Bill.Scales) return FString::Printf(TEXT("Needs %d Dragon Scales (%d)"), Bill.Scales, Have(TEXT("dsc")));
	if (Fine(Bill.Sort) < Bill.Stock) return FString::Printf(TEXT("Needs %d %s of tier 4 or better (%d)"), Bill.Stock, *Bill.Sort, Fine(Bill.Sort));
	if (Fine(TEXT("gem")) < Bill.Gems) return TEXT("Needs an Onyx or a Diamond");
	if (Have(TEXT("core")) < Bill.Cores) return FString::Printf(TEXT("Needs %d Boss Core (%d)"), Bill.Cores, Have(TEXT("core")));
	if (Hero().Gold < Bill.Gold) return FString::Printf(TEXT("Costs %d Cinders"), Bill.Gold);
	if (Hero().Bag.Num() >= BagSpace()) return TEXT("Your bag is full");
	const TArray<FString> Shapes = PatternsFor(Slot_);
	if (Shapes.IsEmpty())
	{
		return TEXT("The forge has no shape for that");
	}
	Hero().Gold -= Bill.Gold;
	Gain(TEXT("dsc"), -Bill.Scales);
	Gain(TEXT("core"), -Bill.Cores);
	Take(Bill.Sort, Bill.Stock);
	Take(TEXT("gem"), Bill.Gems);
	const bool bFlawless = FMath::FRand() < 0.15f;
	const FString Shape = Shapes[FMath::RandHelper(Shapes.Num())];
	FAshenItem Item = MakePlain(FMath::Max(Hero().DeepestFloor, 1) + 2, 3, Slot_, Shape, Hero().HeroClass);
	const TCHAR* Leans[] = { TEXT("hp:.9,vit:.25,arm:.3,str:.12"), TEXT("hp:.5,ene:.3,cdr:.16,mp:.9"), TEXT("dmg:.3,str:.25,crit:.12,spd:.12"), TEXT("dmg:.3,dex:.25,crit:.12,spd:.12"), TEXT("dmg:.32,ene:.25,cdr:.14,mp:.6") };
	const float Deep = Depth(Item.Level) * (bFlawless ? 1.12f : 1.f);
	Item.Armor *= 1.5f;
	ReadPairs(Leans[FMath::Clamp(Design, 0, 4)], [&Item, Deep](FName Stat, float Share) { AddShare(Item, Stat, Share, Deep); });
	if (--Hero().Crystals.FindOrAdd(Crystal) <= 0)
	{
		Hero().Crystals.Remove(Crystal);
	}
	Item.Crystal = FName(*Element);
	Item.CrystalGrade = FCString::Atoi(*Grade);
	CrystalAdds(Item.Crystal, Item.CrystalGrade, Item, 1.f);
	Round(Item);
	Item.Name = FString(bFlawless ? TEXT("Flawless ") : TEXT("")) + TEXT("Dragonscale ") + Shape;
	Item.Forged = true;
	Item.Price *= 2;
	Hero().Bag.Add(Item);
	Save();
	return (bFlawless ? TEXT("Flawless!  Forged ") : TEXT("Forged ")) + Item.Name;
}

// ---- bettering what is owned

int32 UAshenGame::MostEnhanced(const FAshenItem& Item)
{
	const int32 Most[] = { 2, 4, 6, 8 };
	return Most[FMath::Clamp(Item.Rarity, 0, 3)];
}

int32 UAshenGame::EnhanceGold(const FAshenItem& Item)
{
	return FMath::RoundToInt((40.f + Item.Level * 12.f) * (1.f + Item.Enhanced * 0.6f) * (1.f + Item.Rarity * 0.25f));
}

TMap<FName, int32> UAshenGame::EnhanceCost(const FAshenItem& Item)
{
	auto Has = [&Item](const TCHAR* Word) { return Item.Base.Contains(Word); };
	struct FNeed { const TCHAR* First; const TCHAR* Second; const TCHAR* Sort; };
	const FNeed Metal{ TEXT("iron"), TEXT("rune"), TEXT("metal") }, Leather{ TEXT("hide"), TEXT("pelt"), TEXT("leather") }, Cloth{ TEXT("silk"), TEXT("ecto"), TEXT("cloth") },
		Wood{ TEXT("wing"), TEXT("bone"), TEXT("wood") }, Arcane{ TEXT("sigil"), TEXT("gel"), TEXT("gem") }, Gem{ TEXT("sigil"), TEXT("rune"), TEXT("gem") };
	FNeed Need = Metal;
	const FName Class = Item.Class;
	if (Item.Slot == TEXT("Weapon")) Need = Has(TEXT("Staff")) || Has(TEXT("Wand")) || Item.Base == TEXT("Orb") ? Arcane : (Has(TEXT("bow")) || Has(TEXT("Bow"))) && !Has(TEXT("Crossbow")) ? Wood : Metal;
	else if (Item.Slot == TEXT("Offhand")) Need = Has(TEXT("Quiver")) || Has(TEXT("Trap")) ? Leather : Has(TEXT("Orb")) || Has(TEXT("Grimoire")) || Has(TEXT("Crystal")) || Has(TEXT("Charm")) ? Arcane : Metal;
	else if (Item.Slot == TEXT("Ring") || Item.Slot == TEXT("Amulet")) Need = Gem;
	else if (Item.Slot == TEXT("Cape")) Need = Cloth;
	else Need = Class == TEXT("Warrior") || Class == TEXT("Paladin") ? Metal : Class == TEXT("Mage") || Class == TEXT("Necromancer") ? Cloth : Leather;

	const int32 Level_ = Item.Enhanced;
	const TCHAR* Finer = Item.Level >= 20 ? TEXT("3") : Item.Level >= 10 ? TEXT("2") : TEXT("");
	TMap<FName, int32> Cost;
	Cost.Add(FName(*(FString(Need.First) + Finer)), 2 + Level_ * 2);
	Cost.Add(FName(*(FString(Need.Second) + Finer)), 1 + Level_);
	if (Level_ >= 3) Cost.Add(TEXT("core"), Level_ >= 6 ? 2 : 1);
	if (Level_ >= 5) Cost.Add(TEXT("ess"), Level_ >= 7 ? 2 : 1);
	for (const FAshenMaterial& Each : Materials())
	{
		if (Each.Sort() == Need.Sort && Each.Tier() == TierOf(Item.Level))
		{
			Cost.Add(Each.Key, 1 + FMath::DivideAndRoundUp(Level_, 2));
			break;
		}
	}
	return Cost;
}

FAshenItem UAshenGame::Bettered(const FAshenItem& Item)
{
	FAshenItem Out = Item;
	const float By = (1.f + 0.08f * (Item.Enhanced + 1)) / (1.f + 0.08f * Item.Enhanced);
	Scale(Out, By);
	for (int32 Which = 0; float* Stat = StatOf(Out, Which); ++Which)
	{
		FAshenItem Was = Item;
		// Small numbers still show a gain, a tenth at a time.
		*Stat = FMath::RoundToFloat(*Stat * 10.f) / 10.f;
		*Stat = *StatOf(Was, Which) > 0.f ? FMath::Max(*Stat, *StatOf(Was, Which) + 0.1f) : *Stat;
	}
	++Out.Enhanced;
	FString Plain = Item.Name;
	if (Item.Enhanced > 0)
	{
		Plain.RemoveFromEnd(FString::Printf(TEXT(" +%d"), Item.Enhanced));
	}
	Out.Name = FString::Printf(TEXT("%s +%d"), *Plain, Out.Enhanced);
	Out.Price = FMath::RoundToInt(Item.Price * 1.12f);
	return Out;
}

FString UAshenGame::Enhance(int32 Index, bool bWorn)
{
	TArray<FAshenItem>& Items = bWorn ? Hero().Worn : Hero().Bag;
	if (!Items.IsValidIndex(Index))
	{
		return FString();
	}
	FAshenItem& Item = Items[Index];
	if (Item.Enhanced >= MostEnhanced(Item))
	{
		return TEXT("Already at its best");
	}
	const TMap<FName, int32> Cost = EnhanceCost(Item);
	for (const TPair<FName, int32>& Each : Cost)
	{
		if (Have(Each.Key) < Each.Value)
		{
			const FAshenMaterial* Material = MaterialOf(Each.Key);
			return FString::Printf(TEXT("Missing %s (%d/%d)"), Material ? Material->Name : TEXT("stock"), Have(Each.Key), Each.Value);
		}
	}
	const int32 Gold = EnhanceGold(Item);
	if (Hero().Gold < Gold)
	{
		return TEXT("Not enough Cinders");
	}
	Hero().Gold -= Gold;
	for (const TPair<FName, int32>& Each : Cost)
	{
		Gain(Each.Key, -Each.Value);
	}
	Item = Bettered(Item);
	Save();
	return TEXT("It is now ") + Item.Name;
}

void UAshenGame::CrystalAdds(FName Element, int32 Grade, FAshenItem& Item, float Sign)
{
	const float Deep = Depth(Item.Level), G = Grade;
	const bool bWeapon = Item.Slot == TEXT("Weapon");
	auto Effect = [&](const TCHAR* Which, float Amount) { AddEffect(Item, Which, Amount * Sign); };
	if (bWeapon)
	{
		if (Element == TEXT("Fire")) { Effect(TEXT("burn"), 3 + 3 * G); Item.Damage += Sign * FMath::RoundToFloat(1.4f * G * Deep); }
		else if (Element == TEXT("Ice")) { Effect(TEXT("chill"), 3 + 3 * G); Item.Damage += Sign * FMath::RoundToFloat(1.f * G * Deep); }
		else if (Element == TEXT("Lightning")) { Effect(TEXT("shock"), 2 + 2.5f * G); Item.Cooldown += Sign * G; }
		else if (Element == TEXT("Nature")) { Effect(TEXT("pois"), 3 + 3 * G); Item.Damage += Sign * FMath::RoundToFloat(1.f * G * Deep); }
		else if (Element == TEXT("Shadow")) { Effect(TEXT("ls"), 0.6f + 0.6f * G); Item.Crit += Sign * G; }
		else if (Element == TEXT("Holy")) { Effect(TEXT("holy"), 4 + 4 * G); Item.Damage += Sign * FMath::RoundToFloat(0.9f * G * Deep); }
		else if (Element == TEXT("Earth")) { Effect(TEXT("bleed"), 3 + 3 * G); Item.Damage += Sign * FMath::RoundToFloat(1.2f * G * Deep); }
		else if (Element == TEXT("Wind")) { Item.Speed += Sign * (1 + G); Item.Damage += Sign * FMath::RoundToFloat(0.9f * G * Deep); }
		else if (Element == TEXT("Water")) { Effect(TEXT("chill"), 2 + 2 * G); Item.Mana += Sign * FMath::RoundToFloat(3.f * G * Deep); }
		else if (Element == TEXT("Arcane")) { Item.Cooldown += Sign * G; Item.Mana += Sign * FMath::RoundToFloat(2.f * G * Deep); }
		else { Effect(TEXT("ls"), 0.5f + 0.5f * G); Item.Damage += Sign * FMath::RoundToFloat(1.f * G * Deep); }
		return;
	}
	if (Element == TEXT("Fire")) Item.Damage += Sign * FMath::RoundToFloat(1.3f * G * Deep);
	else if (Element == TEXT("Ice")) Item.Armor += Sign * FMath::RoundToFloat(0.8f * G + 0.4f);
	else if (Element == TEXT("Lightning")) Item.Cooldown += Sign * G;
	else if (Element == TEXT("Nature")) Item.Health += Sign * FMath::Max(1.f, FMath::RoundToFloat(0.8f * G * Deep));
	else if (Element == TEXT("Shadow")) Item.Crit += Sign * G;
	else if (Element == TEXT("Holy")) { Item.Health += Sign * FMath::Max(1.f, FMath::RoundToFloat(0.5f * G * Deep)); Item.Mana += Sign * 2.f * G; }
	else if (Element == TEXT("Earth")) { Item.Armor += Sign * FMath::Max(1.f, FMath::RoundToFloat(0.5f * G)); Item.Health += Sign * FMath::Max(1.f, FMath::RoundToFloat(0.4f * G * Deep)); }
	else if (Element == TEXT("Wind")) Item.Speed += Sign * G;
	else if (Element == TEXT("Water")) Item.Mana += Sign * 4.f * G;
	else if (Element == TEXT("Arcane")) { Item.Mana += Sign * 2.f * G; Item.Cooldown += Sign * FMath::RoundToFloat(0.5f * G + 0.4f); }
	else Item.Health += Sign * FMath::Max(1.f, FMath::RoundToFloat(0.7f * G * Deep));
}

FString UAshenGame::GrowCrystal(FName Element, FName Gem)
{
	const FAshenMaterial* Stone = MaterialOf(Gem);
	const FName Mote = MoteOf(Element);
	if (!Stone || Mote.IsNone())
	{
		return TEXT("Choose an element and a gem");
	}
	const int32 Grade = Stone->Tier(), Motes = 3 + 2 * Grade, Gold = FMath::RoundToInt(50.f * FMath::Pow(static_cast<float>(Grade), 1.6f) * (1.f + Hero().Level * 0.04f) / 5.f) * 5;
	const FName Essence = Grade >= 5 ? TEXT("soul") : Grade >= 4 ? TEXT("shard") : Grade >= 3 ? TEXT("dust") : FName();
	if (Have(Mote) < Motes)
	{
		return FString::Printf(TEXT("Needs %d %ss (%d/%d)"), Motes, MaterialOf(Mote)->Name, Have(Mote), Motes);
	}
	if (Have(Gem) < 1)
	{
		return FString::Printf(TEXT("Needs 1 %s"), Stone->Name);
	}
	if (!Essence.IsNone() && Have(Essence) < 1)
	{
		return FString::Printf(TEXT("Needs 1 %s"), MaterialOf(Essence)->Name);
	}
	if (Hero().Gold < Gold)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Gold);
	}
	Hero().Gold -= Gold;
	Gain(Mote, -Motes);
	Gain(Gem, -1);
	if (!Essence.IsNone())
	{
		Gain(Essence, -1);
	}
	++Hero().Crystals.FindOrAdd(FName(*FString::Printf(TEXT("%s:%d"), *Element.ToString(), Grade)));
	Save();
	return FString::Printf(TEXT("Grew a %s Crystal, grade %d"), *AshenStyle::Said(Element), Grade);
}

FString UAshenGame::SetCrystal(FName Crystal, int32 Index, bool bWorn)
{
	TArray<FAshenItem>& Items = bWorn ? Hero().Worn : Hero().Bag;
	FString Element, Grade;
	if (!Items.IsValidIndex(Index) || Hero().Crystals.FindRef(Crystal) < 1 || !Crystal.ToString().Split(TEXT(":"), &Element, &Grade))
	{
		return TEXT("Choose a crystal first");
	}
	FAshenItem& Item = Items[Index];
	const int32 Gold = FMath::RoundToInt((30.f + Item.Level * 8.f) * (1.f + Item.Rarity * 0.3f) / 5.f) * 5;
	if (Hero().Gold < Gold)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Gold);
	}
	Hero().Gold -= Gold;
	if (--Hero().Crystals.FindOrAdd(Crystal) <= 0)
	{
		Hero().Crystals.Remove(Crystal);
	}
	if (Item.CrystalGrade > 0)
	{
		CrystalAdds(Item.Crystal, Item.CrystalGrade, Item, -1.f);
	}
	Item.Crystal = FName(*Element);
	Item.CrystalGrade = FCString::Atoi(*Grade);
	CrystalAdds(Item.Crystal, Item.CrystalGrade, Item, 1.f);
	for (int32 Which = 0; float* Stat = StatOf(Item, Which); ++Which)
	{
		*Stat = FMath::Max(*Stat, 0.f);
	}
	Save();
	return FString::Printf(TEXT("%s now holds a %s Crystal"), *Item.Name, *Element);
}

FString UAshenGame::EnchantWeapon(FName Element)
{
	FAshenItem* Weapon = Hero().Worn.FindByPredicate([](const FAshenItem& Item) { return Item.Slot == TEXT("Weapon"); });
	const FName Mote = MoteOf(Element);
	if (!Weapon || Mote.IsNone() || ((Weapon->Base.Contains(TEXT("bow")) || Weapon->Base.Contains(TEXT("Bow")))))
	{
		return TEXT("Hold a blade, haft or staff to enchant it");
	}
	if (Have(Mote) < 12)
	{
		return FString::Printf(TEXT("Needs 12 %ss (%d/12)"), MaterialOf(Mote)->Name, Have(Mote));
	}
	if (Hero().Gold < 200)
	{
		return TEXT("Costs 200 Cinders");
	}
	Hero().Gold -= 200;
	Gain(Mote, -12);
	if (Weapon->Enchant.IsNone())
	{
		Weapon->Damage = FMath::Max(Weapon->Damage + 1.f, FMath::RoundToFloat(Weapon->Damage * 1.08f));
	}
	Weapon->Enchant = Element;
	Save();
	return FString::Printf(TEXT("%s now carries %s"), *Weapon->Name, *AshenStyle::Said(Element));
}

// ---- wear and mending

int32 UAshenGame::RepairCost()
{
	float Cost = 0.f;
	for (const TArray<FAshenItem>* Items : { &Hero().Worn, &Hero().Bag })
	{
		for (const FAshenItem& Item : *Items)
		{
			Cost += Item.Worn > 0.f ? FMath::Min(Item.Worn / Item.Durability(), 1.f) * Item.Price * 0.2f + 1.f : 0.f;
		}
	}
	return FMath::RoundToInt(Cost);
}

FString UAshenGame::RepairAll()
{
	const int32 Cost = RepairCost();
	if (Cost <= 0)
	{
		return TEXT("Nothing needs mending");
	}
	if (Hero().Gold < Cost)
	{
		return FString::Printf(TEXT("Repairs cost %d Cinders"), Cost);
	}
	Hero().Gold -= Cost;
	for (TArray<FAshenItem>* Items : { &Hero().Worn, &Hero().Bag })
	{
		for (FAshenItem& Item : *Items)
		{
			Item.Worn = 0.f;
		}
	}
	Save();
	return FString::Printf(TEXT("Everything repaired for %d Cinders"), Cost);
}

void UAshenGame::Wear(bool bWeapon)
{
	TArray<FAshenItem*> Picks;
	for (FAshenItem& Item : Hero().Worn)
	{
		if ((Item.Slot == TEXT("Weapon")) == bWeapon && Item.Slot != TEXT("Ring") && Item.Slot != TEXT("Amulet"))
		{
			Picks.Add(&Item);
		}
	}
	if (Picks.Num())
	{
		FAshenItem& Item = *Picks[FMath::RandHelper(Picks.Num())];
		Item.Worn = FMath::Min(Item.Worn + 1.f, Item.Durability());
	}
}

// ---- tools, the cauldron, the table

int32& UAshenGame::ToolRank(int32 Which)
{
	return Which == 0 ? Hero().Pick : Which == 1 ? Hero().Hatchet : Hero().Sickle;
}

int32 UAshenGame::ToolPrice(int32 Which)
{
	const int32 Gold[] = { 0, 0, 250, 700, 1600, 3500 };
	const int32 Next = ToolRank(Which) + 1;
	return Next > (Which == 2 ? 3 : 5) ? 0 : Gold[Next];
}

FString UAshenGame::BetterTool(int32 Which)
{
	const int32 Price = ToolPrice(Which), Now = ToolRank(Which), Need = Which == 2 ? 5 : 8;
	if (Price <= 0)
	{
		return TEXT("Already the best there is");
	}
	const FString Kind = FString::Printf(TEXT("%s%d"), Which == 1 ? TEXT("wood") : TEXT("metal"), Now);
	int32 Held = 0;
	for (const FAshenMaterial& Each : Materials())
	{
		Held += Kind == Each.Kind ? Have(Each.Key) : 0;
	}
	if (Held < Need)
	{
		return FString::Printf(TEXT("Needs %d rank-%d %s (%d/%d)"), Need, Now, Which == 1 ? TEXT("wood") : TEXT("metal"), Held, Need);
	}
	if (Hero().Gold < Price)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Price);
	}
	Hero().Gold -= Price;
	int32 Left = Need;
	for (const FAshenMaterial& Each : Materials())
	{
		if (Kind == Each.Kind && Left > 0)
		{
			const int32 Take = FMath::Min(Left, Have(Each.Key));
			Gain(Each.Key, -Take);
			Left -= Take;
		}
	}
	++ToolRank(Which);
	Save();
	return TEXT("Your tool is better now");
}

int32 UAshenGame::AlchemyLevel()
{
	return FMath::Min(10, FMath::FloorToInt(FMath::Sqrt(Hero().Alchemy / 3.f)));
}

FString UAshenGame::Brew(bool bMana, int32 Quality)
{
	const int32 Level_ = AlchemyLevel(), Tier = Quality + 1;
	const int32 Need = FMath::Max(1, (Quality == 2 ? 3 : 2) - (Level_ >= 4 ? 1 : 0) - (Level_ >= 8 ? 1 : 0));
	TArray<FName> Flowers;
	int32 Held = 0;
	for (const FAshenMaterial& Each : Materials())
	{
		if (Each.Sort() == (bMana ? TEXT("herbmp") : TEXT("herbhp")) && Each.Tier() >= Tier)
		{
			Flowers.Add(Each.Key);
			Held += Have(Each.Key);
		}
	}
	if (Held < Need)
	{
		return FString::Printf(TEXT("Needs %d %s flower%s of rank %d or better (%d)"), Need, bMana ? TEXT("blue") : TEXT("red"), Need > 1 ? TEXT("s") : TEXT(""), Tier, Held);
	}
	const FName Gels[] = { TEXT("gel"), TEXT("gel2"), TEXT("gel3") };
	if (Quality == 2)
	{
		const FName* Gel = nullptr;
		for (const FName& Each : Gels)
		{
			Gel = Gel ? Gel : Have(Each) > 0 ? &Each : nullptr;
		}
		if (!Gel)
		{
			return TEXT("A strong draught needs a scoop of Ooze Gel");
		}
		Gain(*Gel, -1);
	}
	int32 Left = Need;
	for (const FName& Each : Flowers)
	{
		const int32 Take = FMath::Min(Left, Have(Each));
		Gain(Each, -Take);
		Left -= Take;
	}
	const TCHAR* Suffix[] = { TEXT("0"), TEXT(""), TEXT("2") };
	const int32 Made = 2 + (FMath::FRand() < 0.08f * Level_ ? 1 : 0);
	Hero().Potions.FindOrAdd(FName(*(FString(bMana ? TEXT("mp") : TEXT("hp")) + Suffix[FMath::Clamp(Quality, 0, 2)]))) += Made;
	Hero().Alchemy += 1 + Quality;
	Save();
	return FString::Printf(TEXT("Brewed %d %s potions%s"), Made, bMana ? TEXT("mana") : TEXT("health"), AlchemyLevel() > Level_ ? *FString::Printf(TEXT("   Alchemy level %d!"), AlchemyLevel()) : TEXT(""));
}

int32 UAshenGame::DinePrice()
{
	return 30 + Hero().Level * 6;
}

FString UAshenGame::Dine()
{
	if (Hero().Meal >= 3)
	{
		return TEXT("Hob: \"You have eaten well already. Off with you.\"");
	}
	if (Hero().Gold < DinePrice())
	{
		return FString::Printf(TEXT("A hot meal costs %d Cinders"), DinePrice());
	}
	Hero().Gold -= DinePrice();
	Hero().Meal = 3;
	Used.Add(TEXT("rest"));
	Save();
	return TEXT("Mutton, black bread and ember ale. +8% health for the next 3 floors.");
}

FString UAshenGame::Rest()
{
	Used.Add(TEXT("rest"));
	return TEXT("You sit by the fire a while. Health and mana restored.");
}

FString UAshenGame::BuyPouch()
{
	if (Hero().Pouches >= 5)
	{
		return TEXT("Your bag can hold no more pouches");
	}
	if (Hero().Gold < PouchPrice())
	{
		return FString::Printf(TEXT("Costs %d Cinders"), PouchPrice());
	}
	Hero().Gold -= PouchPrice();
	++Hero().Pouches;
	Save();
	return FString::Printf(TEXT("Your bag now has %d places"), BagSpace());
}

bool UAshenGame::UseSupply(FName Key)
{
	int32* Count = Hero().Potions.Find(Key);
	if (!Count || *Count <= 0 || Key == TEXT("fe"))
	{
		return false;
	}
	--*Count;
	Used.Add(Key);
	Save();
	return true;
}

// ---- the fortune teller

namespace
{
	struct FCache { const TCHAR* Name; float Price; int32 Odds[4]; int32 Deeper; };
	const FCache Caches[] = { { TEXT("Rusty Strongbox"), 2.6f, { 46, 38, 14, 2 }, 0 }, { TEXT("Gilded Coffer"), 5.2f, { 0, 45, 48, 7 }, 1 }, { TEXT("Ashen Reliquary"), 11.f, { 0, 0, 75, 25 }, 2 } };
}

int32 UAshenGame::CachePrice(int32 Which)
{
	Which = FMath::Clamp(Which, 0, 2);
	return FMath::Max(10, FMath::RoundToInt(12.f * FMath::Pow(FMath::Max(Hero().DeepestFloor * 1.6f, 1.f), 1.3f) * Caches[Which].Price * (1.f + 0.12f * CacheCount[Which]) / 5.f) * 5);
}

FString UAshenGame::OpenCache(int32 Which)
{
	Which = FMath::Clamp(Which, 0, 2);
	const int32 Price = CachePrice(Which);
	if (Hero().Gold < Price)
	{
		return TEXT("Not enough Cinders");
	}
	if (Hero().Bag.Num() >= BagSpace())
	{
		return TEXT("Your bag is full");
	}
	int32 Roll = FMath::RandHelper(100), Rarity = 0;
	while (Rarity < 3 && Roll >= Caches[Which].Odds[Rarity])
	{
		Roll -= Caches[Which].Odds[Rarity++];
	}
	Hero().Gold -= Price;
	++CacheCount[Which];
	FAshenItem Item = MakeItem(Hero().DeepestFloor + Caches[Which].Deeper, false, true, Rarity);
	Hero().Bag.Add(Item);
	Save();
	return FString(Caches[Which].Name) + TEXT(" opens: ") + Item.Describe();
}

FString UAshenGame::Dice(int32 Bet)
{
	if (Hero().Gold < Bet)
	{
		return TEXT("Not enough Cinders");
	}
	const float Luck = FMath::Min(0.25f, Attributes().Value[4] * 0.005f);
	const int32 A = FMath::RandRange(1, 6), B = FMath::RandRange(1, 6), C = FMath::RandRange(1, 6), D = FMath::RandRange(1, 6);
	const int32 Mine = A + B + (FMath::FRand() < Luck ? 1 : 0), Theirs = C + D;
	Hero().Gold += Mine > Theirs ? Bet : Mine < Theirs ? -Bet : 0;
	Save();
	return FString::Printf(TEXT("You roll %d and %d. The oracle rolls %d and %d. %s"), A, B, C, D,
		Mine > Theirs ? *FString::Printf(TEXT("You win %d Cinders!"), Bet) : Mine < Theirs ? *FString::Printf(TEXT("You lose %d Cinders."), Bet) : TEXT("A tie: nothing changes hands."));
}

// ---- the scabbard

int32 UAshenGame::SheathPrice(FName Body, FName Trim, int32 Design)
{
	const FAshenSheath& Now = Hero().Sheath;
	const FAshenMaterial* A = MaterialOf(Body), *B = MaterialOf(Trim);
	return (Body != Now.Body && A ? 20 * A->Tier() : 0) + (Trim != Now.Trim && B ? 20 * B->Tier() : 0) + (Design != Now.Design ? 90 : 0);
}

FString UAshenGame::MakeSheath(FName Body, FName Trim, int32 Design)
{
	FAshenSheath& Now = Hero().Sheath;
	const int32 Price = SheathPrice(Body, Trim, Design);
	if (Price <= 0)
	{
		return TEXT("That is the scabbard you wear already");
	}
	if (Body != Now.Body && Have(Body) < 3)
	{
		return FString::Printf(TEXT("Needs 3 %s"), MaterialOf(Body)->Name);
	}
	if (Trim != Now.Trim && Have(Trim) < 2)
	{
		return FString::Printf(TEXT("Needs 2 %s"), MaterialOf(Trim)->Name);
	}
	if (Hero().Gold < Price)
	{
		return FString::Printf(TEXT("Costs %d Cinders"), Price);
	}
	Hero().Gold -= Price;
	if (Body != Now.Body) Gain(Body, -3);
	if (Trim != Now.Trim) Gain(Trim, -2);
	Now.Body = Body;
	Now.Trim = Trim;
	Now.Design = Design;
	Save();
	return TEXT("Your new scabbard is ready");
}

// ---- sets

namespace
{
	TSharedPtr<FJsonObject> SetPlan(FName Set)
	{
		const FAshenSetRow Row = AshenData::Row<FAshenSetRow>(TEXT("DT_Sets"), Set);
		TSharedPtr<FJsonObject> Root;
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Row.Extra), Root);
		return Root;
	}
}

FAshenItem UAshenGame::MakeSetPiece(int32 Floor)
{
	TArray<FName> Names;
	TArray<FAshenSetRow> Rows;
	AshenData::Rows(TEXT("DT_Sets"), Names, Rows);
	TArray<int32> Fits;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const bool bOwn = Rows[Index].HeroClass == Hero().HeroClass.ToString();
		if (bOwn || (Rows[Index].HeroClass.IsEmpty() && !Names[Index].ToString().StartsWith(TEXT("R_"))))
		{
			Fits.Add(Index);
		}
	}
	if (Fits.IsEmpty())
	{
		return MakeItem(Floor, true, true);
	}
	const int32 Which = Fits[FMath::RandHelper(Fits.Num())];
	const TSharedPtr<FJsonObject> Plan = SetPlan(Names[Which]);
	const TSharedPtr<FJsonObject>* Pieces = nullptr;
	if (!Plan.IsValid() || !Plan->TryGetObjectField(TEXT("p"), Pieces))
	{
		return MakeItem(Floor, true, true);
	}
	TArray<FString> Slots;
	for (const auto& Each : (*Pieces)->Values)
	{
		Slots.Add(FString(Each.Key));
	}
	// Something still missing, where there is such a piece.
	TArray<FString> Missing = Slots.FilterByPredicate([&](const FString& Each)
	{
		auto Same = [&](const FAshenItem& Item) { return Item.Set == Names[Which] && Item.Slot == FName(*Each); };
		return !Hero().Worn.ContainsByPredicate(Same) && !Hero().Bag.ContainsByPredicate(Same);
	});
	const TArray<FString>& From = Missing.Num() ? Missing : Slots;
	return MakePieceOf(Names[Which], From[FMath::RandHelper(From.Num())], Floor);
}

FAshenItem UAshenGame::MakePieceOf(FName Set, const FString& Slot_, int32 Floor)
{
	const TSharedPtr<FJsonObject> Plan = SetPlan(Set);
	const TSharedPtr<FJsonObject>* Pieces = nullptr;
	if (!Plan.IsValid() || !Plan->TryGetObjectField(TEXT("p"), Pieces) || !(*Pieces)->HasField(Slot_))
	{
		return MakeItem(Floor, true, true);
	}
	const TArray<TSharedPtr<FJsonValue>>& Words = (*Pieces)->GetArrayField(Slot_);
	TArray<FString> Bases = PatternsFor(FName(*Slot_));
	FString Base = Bases.Num() ? Bases[FMath::RandHelper(Bases.Num())] : Slot_;
	for (const FString& Each : Bases)
	{
		TArray<FString> Said;
		Words[0]->AsString().ParseIntoArray(Said, TEXT(" "));
		Base = Said.Num() && Each.Contains(Said.Last()) ? Each : Base;
	}
	for (int32 Index = Words.Num() - 1; Index > 0; --Index)
	{
		// The last word is the shape it takes, where one is given.
		if (const FString Shape = Words[Index]->AsString(); Shape.Len() && FChar::IsUpper(Shape[0]))
		{
			Base = Shape;
			break;
		}
	}
	FAshenItem Item = MakePlain(Floor + 1, 3, FName(*Slot_), Base, Hero().HeroClass);
	Item.Name = Words[0]->AsString();
	Item.Set = Set;
	Round(Item);
	return Item;
}

TArray<FString> UAshenGame::SetLines(FName Set)
{
	TArray<FString> Lines;
	const TSharedPtr<FJsonObject> Plan = SetPlan(Set);
	if (!Plan.IsValid())
	{
		return Lines;
	}
	int32 Count = 0;
	for (const FAshenItem& Item : Hero().Worn)
	{
		Count += Item.Set == Set ? 1 : 0;
	}
	Lines.Add(FString::Printf(TEXT("%s (%d worn)"), *Plan->GetStringField(TEXT("n")), Count));
	for (const TSharedPtr<FJsonValue>& Each : Plan->GetArrayField(TEXT("b")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Pair = Each->AsArray();
		if (Pair.Num() < 2)
		{
			continue;
		}
		const TSharedPtr<FJsonObject> Gives = Pair[1]->AsObject();
		FString Text;
		const TSharedPtr<FJsonObject>* Stats = nullptr;
		if (Gives->TryGetObjectField(TEXT("st"), Stats))
		{
			for (const auto& Stat : (*Stats)->Values)
			{
				const FString Key(Stat.Key);
				const bool bShare = Key == TEXT("crit") || Key == TEXT("spd") || Key == TEXT("cdr") || Key == TEXT("dmg") || Key == TEXT("arm");
				Text = Sum(Text, FString::Printf(TEXT("+%.0f%s %s"), Stat.Value->AsNumber() * (Key == TEXT("hp") ? 0.1 * FAshenMeter::Told : 1.0), bShare ? TEXT("%") : TEXT(""),
					Key == TEXT("hp") ? TEXT("health") : Key == TEXT("mp") ? TEXT("mana") : Key == TEXT("dmg") ? TEXT("damage") : Key == TEXT("arm") ? TEXT("armor") : Key == TEXT("spd") ? TEXT("speed")
					: Key == TEXT("cdr") ? TEXT("cooldown") : *Key));
			}
		}
		if (Gives->TryGetObjectField(TEXT("tp"), Stats))
		{
			for (const auto& Stat : (*Stats)->Values)
			{
				Text = Sum(Text, FString::Printf(TEXT("+%.0f%% %s damage"), Stat.Value->AsNumber(), *FString(Stat.Key)));
			}
		}
		double Number = 0.0;
		if (Gives->TryGetNumberField(TEXT("ls"), Number)) Text = Sum(Text, FString::Printf(TEXT("%.0f%% life steal"), Number));
		if (Gives->TryGetNumberField(TEXT("mk"), Number)) Text = Sum(Text, FString::Printf(TEXT("kills restore %.0f%% mana"), Number));
		if (Gives->TryGetNumberField(TEXT("cdm"), Number)) Text = Sum(Text, FString::Printf(TEXT("+%.0f%% critical damage"), Number));
		if (Gives->TryGetNumberField(TEXT("mm"), Number)) Text = Sum(Text, FString::Printf(TEXT("followers hit %.0f%% harder"), Number));
		Lines.Add(FString::Printf(TEXT("%s%d pieces: %s"), Count >= static_cast<int32>(Pair[0]->AsNumber()) ? TEXT("✔ ") : TEXT(""), static_cast<int32>(Pair[0]->AsNumber()), *Text));
	}
	return Lines;
}

void UAshenGame::AddSets(FAshenTotals& Sum_)
{
	TMap<FName, int32> Counts;
	for (const FAshenItem& Item : Hero().Worn)
	{
		if (!Item.Set.IsNone())
		{
			++Counts.FindOrAdd(Item.Set);
		}
	}
	for (const TPair<FName, int32>& Each : Counts)
	{
		// Read once and kept: this is asked for many times a second.
		static TMap<FName, TSharedPtr<FJsonObject>> Read;
		TSharedPtr<FJsonObject>& Plan = Read.FindOrAdd(Each.Key);
		if (!Plan.IsValid())
		{
			Plan = SetPlan(Each.Key);
		}
		if (!Plan.IsValid())
		{
			continue;
		}
		for (const TSharedPtr<FJsonValue>& Step : Plan->GetArrayField(TEXT("b")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Pair = Step->AsArray();
			if (Pair.Num() < 2 || Each.Value < Pair[0]->AsNumber())
			{
				continue;
			}
			const TSharedPtr<FJsonObject> Gives = Pair[1]->AsObject();
			const TSharedPtr<FJsonObject>* Stats = nullptr;
			if (Gives->TryGetObjectField(TEXT("st"), Stats))
			{
				double Value = 0.0;
				if ((*Stats)->TryGetNumberField(TEXT("dmg"), Value)) Sum_.Damage += Value;
				if ((*Stats)->TryGetNumberField(TEXT("hp"), Value)) Sum_.Health += Value * 0.1;
				if ((*Stats)->TryGetNumberField(TEXT("mp"), Value)) Sum_.Mana += Value;
				if ((*Stats)->TryGetNumberField(TEXT("arm"), Value)) Sum_.Armor += Value;
				if ((*Stats)->TryGetNumberField(TEXT("crit"), Value)) Sum_.Crit += Value;
				if ((*Stats)->TryGetNumberField(TEXT("spd"), Value)) Sum_.Speed += Value;
				if ((*Stats)->TryGetNumberField(TEXT("cdr"), Value)) Sum_.CooldownCut += Value;
			}
			if (Gives->TryGetObjectField(TEXT("tp"), Stats))
			{
				for (const auto& Stat : (*Stats)->Values)
				{
					Sum_.Elements.FindOrAdd(FName(*FString(Stat.Key))) += Stat.Value->AsNumber();
				}
			}
			double Number = 0.0;
			if (Gives->TryGetNumberField(TEXT("ls"), Number)) Sum_.Effects.FindOrAdd(TEXT("ls")) += Number;
			if (Gives->TryGetNumberField(TEXT("mk"), Number)) Sum_.ManaPerKill += Number;
			if (Gives->TryGetNumberField(TEXT("cdm"), Number)) Sum_.CritDamage += Number;
			if (Gives->TryGetNumberField(TEXT("mm"), Number)) Sum_.Followers += Number;
		}
	}
}
