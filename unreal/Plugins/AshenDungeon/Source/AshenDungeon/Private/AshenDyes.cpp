#include "AshenDyes.h"

#include "AshenSave.h"

namespace
{
	struct FChestLook
	{
		const TCHAR* Class;
		const TCHAR* Base;
		const TCHAR* Cloth;
		const TCHAR* Second;
		const TCHAR* Sash;
		const TCHAR* Hem;
		const TCHAR* Plate;
		const TCHAR* Mail;
	};
	const FChestLook Chests[] = {
		{ TEXT("Warrior"), TEXT("Battle Tunic"), TEXT("#b8352a"), TEXT("#6a2a22"), TEXT(""), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Warrior"), TEXT("Plate"), TEXT("#8f98a2"), TEXT("#4a4f58"), TEXT(""), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Warrior"), TEXT("Furhide"), TEXT("#6a4a2a"), TEXT("#4a3a2a"), TEXT("#3a2a1c"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Robe"), TEXT("#3a62c8"), TEXT("#2a4aa0"), TEXT(""), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Archmage Robe"), TEXT("#5a3aa8"), TEXT("#3a2a80"), TEXT("#f0c850"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Mage Coat"), TEXT("#2a5a7a"), TEXT("#1a3a50"), TEXT("#c8a060"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Leather Vest"), TEXT("#5a4026"), TEXT("#2e2218"), TEXT("#2a1a10"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Cloaked Jerkin"), TEXT("#2e2a28"), TEXT("#1e1a18"), TEXT("#7a2a2a"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Duelist Coat"), TEXT("#4a3a2e"), TEXT("#2a2018"), TEXT("#2a1a10"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Paladin"), TEXT("Surcoat"), TEXT("#f0ead0"), TEXT("#c8b878"), TEXT(""), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Paladin"), TEXT("Aegis Plate"), TEXT("#e8e0c0"), TEXT("#a89a60"), TEXT(""), TEXT(""), TEXT("#f0e6b8"), TEXT("") },
		{ TEXT("Paladin"), TEXT("Bulwark Mail"), TEXT("#c8ccd4"), TEXT("#6a7078"), TEXT("#2a4a9a"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Ranger"), TEXT("Leathers"), TEXT("#7a5a34"), TEXT("#4a3a24"), TEXT("#3a2a18"), TEXT(""), TEXT(""), TEXT("#8d969f") },
		{ TEXT("Ranger"), TEXT("Mail Brigandine"), TEXT("#5a4026"), TEXT("#3a2a1a"), TEXT(""), TEXT(""), TEXT(""), TEXT("#8d969f") },
		{ TEXT("Ranger"), TEXT("Ranger Cloak"), TEXT("#6a4a2a"), TEXT("#3a2c1c"), TEXT("#3a2a18"), TEXT(""), TEXT(""), TEXT("#8d969f") },
		{ TEXT("Necromancer"), TEXT("Scaled Shroud"), TEXT("#3a2a52"), TEXT("#241838"), TEXT(""), TEXT("#8a5ad0"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Bone Scale Robe"), TEXT("#4a2a68"), TEXT("#2a1a40"), TEXT(""), TEXT("#b06ae0"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Grave Scale Coat"), TEXT("#2a2a3a"), TEXT("#1a1a28"), TEXT(""), TEXT("#7aff9a"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Hide Robe"), TEXT("#3f7a4e"), TEXT("#2a4a38"), TEXT("#c8a050"), TEXT("#e8c34a"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Feathered Mantle"), TEXT("#6a4a2a"), TEXT("#4a3220"), TEXT("#e8c34a"), TEXT("#9be39b"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Spirit Coat"), TEXT("#2a5a7a"), TEXT("#1a3a50"), TEXT("#c8a060"), TEXT("#ffb347"), TEXT(""), TEXT("") },
		{ TEXT("Warrior"), TEXT("Brigandine"), TEXT("#5a3a2a"), TEXT("#3a2418"), TEXT("#7a1f14"), TEXT(""), TEXT(""), TEXT("#8d969f") },
		{ TEXT("Warrior"), TEXT("Gladiator Harness"), TEXT("#8a5a2a"), TEXT("#4a3018"), TEXT("#b8352a"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Warrior"), TEXT("Blackened Plate"), TEXT("#3a383e"), TEXT("#1e1c22"), TEXT(""), TEXT(""), TEXT("#3a383e"), TEXT("") },
		{ TEXT("Warrior"), TEXT("Wolfguard Mail"), TEXT("#6a6a70"), TEXT("#3a3a40"), TEXT("#3a2a1c"), TEXT(""), TEXT(""), TEXT("#9aa0a8") },
		{ TEXT("Warrior"), TEXT("Champion Tabard"), TEXT("#2a3a7a"), TEXT("#1a2450"), TEXT("#e0c050"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Ember Vestments"), TEXT("#a8321e"), TEXT("#6a1a10"), TEXT("#f0a030"), TEXT("#f0a030"), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Frostweave Robe"), TEXT("#cfe6f4"), TEXT("#6a9ab8"), TEXT("#4a7aa8"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Scholar Coat"), TEXT("#4a3a2a"), TEXT("#2a2018"), TEXT("#c8a060"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Starlit Mantle"), TEXT("#1a1a3a"), TEXT("#0e0e24"), TEXT("#d8c8ff"), TEXT("#d8c8ff"), TEXT(""), TEXT("") },
		{ TEXT("Mage"), TEXT("Verdant Robe"), TEXT("#3a6a3a"), TEXT("#24482a"), TEXT("#c8a050"), TEXT("#9be39b"), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Nightblade Leathers"), TEXT("#1e1c22"), TEXT("#121014"), TEXT("#4a1a2a"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Corsair Coat"), TEXT("#7a2a22"), TEXT("#3a1410"), TEXT("#e0c050"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Viper Vest"), TEXT("#3a5a2a"), TEXT("#22381a"), TEXT("#1a2a12"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Ashen Wrap"), TEXT("#8a8680"), TEXT("#4a4844"), TEXT("#2a2826"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Rogue"), TEXT("Duskmail"), TEXT("#3a2e4a"), TEXT("#221a2e"), TEXT("#a878e8"), TEXT(""), TEXT(""), TEXT("#7a7484") },
		{ TEXT("Paladin"), TEXT("Sunforged Plate"), TEXT("#f0d890"), TEXT("#b8902a"), TEXT(""), TEXT(""), TEXT("#f8e8a8"), TEXT("") },
		{ TEXT("Paladin"), TEXT("Templar Surcoat"), TEXT("#f4f0e4"), TEXT("#b82a2a"), TEXT("#b82a2a"), TEXT(""), TEXT(""), TEXT("#a8b0b8") },
		{ TEXT("Paladin"), TEXT("Dawnguard Mail"), TEXT("#d8dce4"), TEXT("#7a8290"), TEXT(""), TEXT(""), TEXT(""), TEXT("#c8ccd4") },
		{ TEXT("Paladin"), TEXT("Grey Warden"), TEXT("#6a7078"), TEXT("#3a4048"), TEXT("#2a2e34"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Paladin"), TEXT("Crimson Oath"), TEXT("#7a1a1a"), TEXT("#3a0e0e"), TEXT(""), TEXT(""), TEXT("#7a5a5a"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Woodstalker"), TEXT("#3a5a2a"), TEXT("#22381a"), TEXT("#2a1a10"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Ranger"), TEXT("Snow Tracker"), TEXT("#d8dce0"), TEXT("#8a9098"), TEXT("#5a6068"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Ranger"), TEXT("Redfeather Coat"), TEXT("#8a2a1e"), TEXT("#4a1610"), TEXT("#e0b050"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Ranger"), TEXT("Marsh Leathers"), TEXT("#4a4a2a"), TEXT("#2a2a18"), TEXT("#6a5a2a"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Ranger"), TEXT("Hawk Brigandine"), TEXT("#6a5a4a"), TEXT("#3a3028"), TEXT("#2a2018"), TEXT(""), TEXT(""), TEXT("#9aa0a8") },
		{ TEXT("Necromancer"), TEXT("Crypt Vestments"), TEXT("#2a2a2e"), TEXT("#18181c"), TEXT(""), TEXT("#7aff9a"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Bloodbound Robe"), TEXT("#4a0e14"), TEXT("#2a080c"), TEXT(""), TEXT("#ff4a5a"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Ossuary Coat"), TEXT("#c8bea8"), TEXT("#7a7060"), TEXT("#3a3430"), TEXT("#2a2a2a"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Frostgrave Shroud"), TEXT("#3a4a5a"), TEXT("#1e2a36"), TEXT(""), TEXT("#9fe8ff"), TEXT(""), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Plague Doctor Coat"), TEXT("#2a3020"), TEXT("#161a10"), TEXT("#4a3a1e"), TEXT("#9aff5a"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Thunder Mantle"), TEXT("#2a3a6a"), TEXT("#1a2448"), TEXT("#ffe94a"), TEXT("#ffe94a"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Earthen Hides"), TEXT("#6a5a3a"), TEXT("#4a3a24"), TEXT("#8a6a3a"), TEXT("#c8a060"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Tidecaller Robe"), TEXT("#1e5a6a"), TEXT("#123a48"), TEXT("#e8e0c8"), TEXT("#9fe8ff"), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Ember Totem Coat"), TEXT("#7a3a1a"), TEXT("#4a200e"), TEXT("#ffb040"), TEXT(""), TEXT(""), TEXT("") },
		{ TEXT("Shaman"), TEXT("Spiritwalker Shroud"), TEXT("#e8e4d8"), TEXT("#8a8678"), TEXT("#3f7a4e"), TEXT("#9be39b"), TEXT(""), TEXT("") } };

	struct FHelmLook
	{
		const TCHAR* Class;
		const TCHAR* Base;
		const TCHAR* Cloth;
		const TCHAR* Trim;
	};
	const FHelmLook Helms[] = {
		{ TEXT("Warrior"), TEXT("Greathelm"), TEXT("#c0392b"), TEXT("") },
		{ TEXT("Warrior"), TEXT("Plumed Helm"), TEXT("#e0c050"), TEXT("") },
		{ TEXT("Mage"), TEXT("Wizard Hat"), TEXT("#3a62c8"), TEXT("") },
		{ TEXT("Mage"), TEXT("Wide Hat"), TEXT("#2a5a7a"), TEXT("") },
		{ TEXT("Mage"), TEXT("Pointed Hood"), TEXT("#5a3aa8"), TEXT("") },
		{ TEXT("Mage"), TEXT("Magister Hood"), TEXT("#2a4aa0"), TEXT("") },
		{ TEXT("Mage"), TEXT("Starcaller Cowl"), TEXT("#1a1a3a"), TEXT("#d8c8ff") },
		{ TEXT("Rogue"), TEXT("Hood"), TEXT("#7a6044"), TEXT("#d0a850") },
		{ TEXT("Rogue"), TEXT("Cowl"), TEXT("#54506a"), TEXT("#a878e8") },
		{ TEXT("Rogue"), TEXT("Masked Hood"), TEXT("#3a2e26"), TEXT("#8a6a3a") },
		{ TEXT("Rogue"), TEXT("Crimson Hood"), TEXT("#6a1a1a"), TEXT("#e0c050") },
		{ TEXT("Rogue"), TEXT("Shadow Cowl"), TEXT("#1e1c22"), TEXT("#4a4a58") },
		{ TEXT("Paladin"), TEXT("Gilded Greathelm"), TEXT("#f0e6b8"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Cap"), TEXT("#58a634"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Hood"), TEXT("#4c9a30"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Antlered Hood"), TEXT("#5aa03c"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Snow Hood"), TEXT("#d8dce0"), TEXT("") },
		{ TEXT("Ranger"), TEXT("Crimson Cap"), TEXT("#8a2a1e"), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Dark Hood"), TEXT("#2a1a40"), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Plague Mask"), TEXT("#26331f"), TEXT("") },
		{ TEXT("Necromancer"), TEXT("Frost Hood"), TEXT("#3a4a5a"), TEXT("#9fe8ff") },
		{ TEXT("Shaman"), TEXT("Spirit Hood"), TEXT("#3f7a4e"), TEXT("") } };

	/** What a class wears before it finds anything, and the colours it keeps throughout. */
	struct FClassLook
	{
		const TCHAR* Class;
		const TCHAR* Cloth;
		const TCHAR* Second;
		const TCHAR* Sash;
		const TCHAR* Boots;
		const TCHAR* Gloves;
		const TCHAR* Trim;
		const TCHAR* Cape;
	};
	const FClassLook Classes[] = {
		{ TEXT("Warrior"), TEXT("#b9a98a"), TEXT("#5a4a38"), TEXT("#4a3626"), TEXT("#3a2a1c"), TEXT("#5a4636"), TEXT("#d4a017"), TEXT("#8a2018") },
		{ TEXT("Mage"), TEXT("#cdbf9c"), TEXT("#4a4a60"), TEXT("#7a5a3a"), TEXT("#3a2a1c"), TEXT("#e8d4a0"), TEXT("#f0c850"), TEXT("#3a2a70") },
		{ TEXT("Rogue"), TEXT("#6a5238"), TEXT("#2e2a26"), TEXT("#3a2a1c"), TEXT("#3a2c20"), TEXT("#4a3a2a"), TEXT("#e8b830"), TEXT("#2a2630") },
		{ TEXT("Paladin"), TEXT("#e8e2d0"), TEXT("#6a5a44"), TEXT("#8a6a2a"), TEXT("#6a5a3a"), TEXT("#e8d8a0"), TEXT("#d4a017"), TEXT("#2f4f90") },
		{ TEXT("Ranger"), TEXT("#4a7a30"), TEXT("#4a4030"), TEXT("#4a3220"), TEXT("#4a3220"), TEXT("#5a4020"), TEXT("#c8a060"), TEXT("#3f5a2a") },
		{ TEXT("Necromancer"), TEXT("#3a2e4a"), TEXT("#241c30"), TEXT("#6a4a7a"), TEXT("#1a1020"), TEXT("#3a2a50"), TEXT("#7aff9a"), TEXT("#2a1a40") },
		{ TEXT("Shaman"), TEXT("#3f7a4e"), TEXT("#2a4a38"), TEXT("#c8a050"), TEXT("#4a3220"), TEXT("#6a4a2a"), TEXT("#e8c34a"), TEXT("#6a4a2a") } };

	FColor Hex(const TCHAR* Text)
	{
		return FColor::FromHex(Text);
	}

	/** Mixes as the web game does, on the colours as written. */
	FColor Mix(const FColor& A, const FColor& B, float Share)
	{
		auto One = [Share](uint8 X, uint8 Y) { return uint8(FMath::Clamp(FMath::RoundToInt(X + (float(Y) - X) * Share), 0, 255)); };
		return FColor(One(A.R, B.R), One(A.G, B.G), One(A.B, B.B));
	}

	FColor RarityColour(int32 Rarity)
	{
		static const TCHAR* Colours[] = { TEXT("#b8b0a0"), TEXT("#4a8cf0"), TEXT("#f0c33a"), TEXT("#ff7a2a") };
		return Hex(Colours[FMath::Clamp(Rarity, 0, 3)]);
	}

	/** Better pieces are of brighter metal. */
	FColor MetalOf(int32 Rarity)
	{
		switch (FMath::Clamp(Rarity, 0, 3))
		{
		case 1: return Hex(TEXT("#b5bec7"));
		case 2: return Mix(Hex(TEXT("#b9c2cc")), RarityColour(2), 0.16f);
		case 3: return Mix(Hex(TEXT("#c4ccd6")), RarityColour(3), 0.12f);
		default: return Hex(TEXT("#8d939a"));
		}
	}

	/** Cloth takes a little of the rarity's colour, and drifts a little so that two alike still differ. */
	FColor ClothOf(const FColor& Cloth, const FAshenItem* Item)
	{
		if (!Item)
		{
			return Cloth;
		}
		static const TCHAR* Drift[] = { TEXT("#c0392b"), TEXT("#2e86c1"), TEXT("#27ae60"), TEXT("#8e44ad"), TEXT("#d68910"), TEXT("#16a085"),
			TEXT("#7f8c8d"), TEXT("#c0709a"), TEXT("#b8860b"), TEXT("#2c3e50"), TEXT("#e8e0c8"), TEXT("#6a4a2a") };
		const uint32 Seed = FCrc::StrCrc32(*FString::Printf(TEXT("%s|%d|%d|%.2f"), *Item->Name, Item->Level, Item->Rarity, Item->Armor + Item->Health));
		const FColor Tinted = Item->Rarity > 0 ? Mix(Cloth, RarityColour(Item->Rarity), 0.08f * Item->Rarity) : Cloth;
		return Item->Rarity > 0 ? Mix(Tinted, Hex(Drift[Seed % UE_ARRAY_COUNT(Drift)]), 0.1f) : Tinted;
	}

	FAshenDyes Dyes(const FColor& Metal, const FColor& Cloth, const FColor& Leather, const FColor& Trim)
	{
		FAshenDyes Out;
		Out.Metal = FLinearColor(Metal);
		Out.Cloth = FLinearColor(Cloth);
		Out.Leather = FLinearColor(Leather);
		Out.Trim = FLinearColor(Trim);
		return Out;
	}
}

namespace
{
	struct FHairLook
	{
		const TCHAR* Class;
		const TCHAR* Colour;
		const TCHAR* File;
	};
	const FHairLook Hairs[] = {
		{ TEXT("Warrior"), TEXT("#d8dae2"), TEXT("kshort") }, { TEXT("Mage"), TEXT("#3a2060"), TEXT("klong") }, { TEXT("Rogue"), TEXT("#a6a4c4"), TEXT("kpony") },
		{ TEXT("Paladin"), TEXT("#f4e8b8"), TEXT("kshort") }, { TEXT("Ranger"), TEXT("#e8d27c"), TEXT("kpony") },
		{ TEXT("Necromancer"), TEXT("#e4e0f4"), TEXT("klong") }, { TEXT("Shaman"), TEXT("#8a5a38"), TEXT("kbraid") } };

	const FHairLook& HairLook(FName HeroClass)
	{
		for (const FHairLook& Each : Hairs)
		{
			if (HeroClass == Each.Class)
			{
				return Each;
			}
		}
		return Hairs[0];
	}
}

const TCHAR* FAshenPalette::HairOf(FName HeroClass)
{
	return HairLook(HeroClass).File;
}

FAshenPalette::FAshenPalette(FName HeroClass, const TArray<FAshenItem>& Worn)
{
	const FClassLook* Class = &Classes[0];
	for (const FClassLook& Each : Classes)
	{
		if (HeroClass == Each.Class)
		{
			Class = &Each;
		}
	}
	Hair = FLinearColor(Hex(HairLook(HeroClass).Colour));
	auto In = [&Worn](const TCHAR* Slot) { return Worn.FindByPredicate([Slot](const FAshenItem& Item) { return Item.Slot == Slot; }); };
	auto TrimOf = [](const FColor& Usual, const FAshenItem* Item) { return Item && Item->Rarity >= 2 ? RarityColour(Item->Rarity) : Usual; };
	const FColor Hide = Hex(TEXT("#4a3020"));
	const FColor ClassTrim = Hex(Class->Trim);

	const FAshenItem* Armor = In(TEXT("Armor"));
	FColor Cloth = Hex(Class->Cloth), Second = Hex(Class->Second), Sash = Hex(Class->Sash), Trim = ClassTrim;
	FColor Metal = MetalOf(Armor ? Armor->Rarity : 0);
	if (Armor)
	{
		// A piece made for another class keeps that class's colours.
		const FName Maker = Armor->Class.IsNone() ? HeroClass : Armor->Class;
		const FChestLook* Look = nullptr;
		for (const FChestLook& Each : Chests)
		{
			if (Armor->Base == Each.Base && (!Look || Maker == Each.Class))
			{
				Look = &Each;
			}
		}
		if (Look)
		{
			Cloth = Hex(Look->Cloth);
			Second = Hex(Look->Second);
			Sash = *Look->Sash ? Hex(Look->Sash) : Hide;
			Trim = *Look->Hem ? Hex(Look->Hem) : ClassTrim;
			if (*Look->Plate)
			{
				Metal = Mix(Hex(Look->Plate), Metal, 0.15f);
			}
			else if (*Look->Mail)
			{
				Metal = Mix(Hex(Look->Mail), Metal, 0.5f);
			}
		}
	}
	const FColor ChestCloth = ClothOf(Cloth, Armor);
	Chest = Dyes(Metal, ChestCloth, Sash, TrimOf(Trim, Armor));

	const FAshenItem* Hat = In(TEXT("Helm"));
	FColor HatCloth = ChestCloth, HatTrim = Trim;
	if (Hat)
	{
		const FName Maker = Hat->Class.IsNone() ? HeroClass : Hat->Class;
		for (const FHelmLook& Each : Helms)
		{
			if (Hat->Base == Each.Base && Maker == Each.Class)
			{
				// Its own colour, leaning to what it is worn with.
				HatCloth = Mix(Hex(Each.Cloth), ChestCloth, 0.4f);
				HatTrim = *Each.Trim ? Hex(Each.Trim) : HatTrim;
			}
		}
	}
	// A helm of a named suit is of the suit's metal.
	const bool bSuit = Armor && Hat && Armor->Rarity == Hat->Rarity;
	Helm = Dyes(bSuit ? Metal : MetalOf(Hat ? Hat->Rarity : 0), ClothOf(HatCloth, Hat), Hide, TrimOf(HatTrim, Hat));

	// The smaller pieces take after the chest, so that what is worn goes together.
	auto Matched = [&](const TCHAR* Slot, const FColor& OfCloth, const FColor& OfLeather)
	{
		const FAshenItem* Item = In(Slot);
		const bool bSame = Armor && Item && Item->Rarity == Armor->Rarity;
		return Dyes(bSame ? Metal : MetalOf(Item ? Item->Rarity : 0), ClothOf(OfCloth, Item), OfLeather, TrimOf(Trim, Item));
	};
	Shoulder = Matched(TEXT("Shoulder"), ChestCloth, Mix(Hide, Second, 0.5f));
	Hands = Matched(TEXT("Hands"), Second, Mix(Hex(Class->Gloves), Hide, 0.35f));
	Legs = Matched(TEXT("Legs"), Second, Mix(Hide, Second, 0.6f));
	Feet = Matched(TEXT("Feet"), Second, Hex(Class->Boots));

	const FAshenItem* Back = In(TEXT("Cape"));
	const FColor BackTrim = Back && Back->Rarity >= 1 ? RarityColour(Back->Rarity) : Hex(TEXT("#9a8458"));
	const FColor BackCloth = ClothOf(Hex(Class->Cape), Back);
	Cape = Dyes(MetalOf(0), BackCloth, Mix(BackCloth, FColor::Black, 0.4f), BackTrim);

	// Regalia looks like what it was cut from: the hill, the swallowed sun, the black water and the winter.
	struct FCut { const TCHAR* Set; const TCHAR* Metal; const TCHAR* Cloth; const TCHAR* Trim; const TCHAR* Leather; const TCHAR* Cape; };
	static const FCut Cuts[] = { { TEXT("R_skarn"), TEXT("#8a887c"), TEXT("#4a5a26"), TEXT("#d8913a"), TEXT("#4a3826"), TEXT("#2e3a1a") }, { TEXT("R_ash"), TEXT("#8a5a3a"), TEXT("#7a2c1a"), TEXT("#ff8a3a"), TEXT("#4a2c1e"), TEXT("#54201a") },
		{ TEXT("R_vhool"), TEXT("#5a6a4a"), TEXT("#24423a"), TEXT("#8ad06a"), TEXT("#2a2a1a"), TEXT("#122820") }, { TEXT("R_hrim"), TEXT("#d8e4ee"), TEXT("#4a6a8a"), TEXT("#8ad8ff"), TEXT("#2a3448"), TEXT("#16243a") } };
	struct FPlace { const TCHAR* Slot; FAshenDyes FAshenPalette::* Dye; };
	static const FPlace Places[] = { { TEXT("Armor"), &FAshenPalette::Chest }, { TEXT("Helm"), &FAshenPalette::Helm }, { TEXT("Shoulder"), &FAshenPalette::Shoulder }, { TEXT("Hands"), &FAshenPalette::Hands },
		{ TEXT("Legs"), &FAshenPalette::Legs }, { TEXT("Feet"), &FAshenPalette::Feet }, { TEXT("Cape"), &FAshenPalette::Cape } };
	for (const FPlace& Place : Places)
	{
		const FAshenItem* Piece = In(Place.Slot);
		for (const FCut& Cut : Cuts)
		{
			if (Piece && Piece->Set == Cut.Set)
			{
				FAshenDyes& Dye = this->*Place.Dye;
				Dye.Metal = FLinearColor(Hex(Cut.Metal));
				Dye.Cloth = FLinearColor(Hex(Place.Dye == &FAshenPalette::Cape ? Cut.Cape : Cut.Cloth));
				Dye.Trim = FLinearColor(Hex(Cut.Trim));
				Dye.Leather = FLinearColor(Hex(Cut.Leather));
			}
		}
	}
}

FAshenPalette::FAshenPalette(const FString& Cloth, const FString& Second, const FString& HairColour)
{
	const FColor Main = Hex(*Cloth), Other = Hex(*Second), Hide = Hex(TEXT("#4a3020")), Iron = Hex(TEXT("#8d939a")), Brass = Hex(TEXT("#b08a4a"));
	Chest = Dyes(Iron, Main, Mix(Hide, Other, 0.3f), Mix(Brass, Main, 0.25f));
	Helm = Dyes(Iron, Mix(Main, Other, 0.35f), Hide, Brass);
	Shoulder = Dyes(Iron, Other, Hide, Brass);
	Hands = Legs = Dyes(Iron, Other, Mix(Hide, Other, 0.5f), Brass);
	Feet = Dyes(Iron, Other, Hex(TEXT("#3a2a1c")), Brass);
	Cape = Chest;
	Hair = FLinearColor(Hex(*HairColour));
}

void FAshenPalette::Skinned(int32 Which)
{
	static const TCHAR* Skins[] = { TEXT("#f6dcc6"), TEXT("#f0cfae"), TEXT("#e8c09a"), TEXT("#dcae84"), TEXT("#c99468"), TEXT("#b07a50"),
		TEXT("#94623e"), TEXT("#7a4c30"), TEXT("#5e3824"), TEXT("#46291b"), TEXT("#d8c4c8"), TEXT("#a8b4a0") };
	const FLinearColor Chosen(Hex(Skins[FMath::Clamp(Which, 0, UE_ARRAY_COUNT(Skins) - 1)]));
	// The files are painted with a middling pink skin.
	const FLinearColor Painted(Hex(TEXT("#e0ae90")));
	Skin = FLinearColor(Chosen.R / Painted.R, Chosen.G / Painted.G, Chosen.B / Painted.B);
}

void FAshenPalette::Of(const FAshenPerson& Person)
{
	if (!Person.Shaped)
	{
		return;
	}
	static const TCHAR* Shades[] = { TEXT("#15110f"), TEXT("#2b1c14"), TEXT("#4a2f1e"), TEXT("#6e4527"), TEXT("#94602f"), TEXT("#b98a48"), TEXT("#d9b56c"),
		TEXT("#efe0b0"), TEXT("#8a3418"), TEXT("#b8501e"), TEXT("#8c8a86"), TEXT("#dcd9d2"), TEXT("#3a4a78"), TEXT("#6a2a5a"), TEXT("#2f5a4a") };
	Skinned(Person.Skin);
	Hair = FLinearColor(Hex(Shades[FMath::Clamp(Person.HairColour, 0, UE_ARRAY_COUNT(Shades) - 1)]));
}

const FAshenDyes& FAshenPalette::For(const FString& File) const
{
	if (File.StartsWith(TEXT("ae"))) return Helm;
	if (File.StartsWith(TEXT("as"))) return Shoulder;
	if (File.StartsWith(TEXT("ah"))) return Hands;
	if (File.StartsWith(TEXT("al")) && !File.StartsWith(TEXT("aleath"))) return Legs;
	if (File.StartsWith(TEXT("af"))) return Feet;
	return Chest;
}
