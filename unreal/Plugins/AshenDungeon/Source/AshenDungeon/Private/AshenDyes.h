#pragma once

#include "CoreMinimal.h"

struct FAshenItem;
struct FAshenPerson;

/** The four materials every worn piece is made of, each with its own colour. */
struct FAshenDyes
{
	FLinearColor Metal, Cloth, Leather, Trim;
};

/** What each slot is dyed, by the wearer's class and what is worn: the web game's own colours. */
struct FAshenPalette
{
	FAshenDyes Chest, Helm, Shoulder, Hands, Legs, Feet, Cape;
	FLinearColor Hair = FLinearColor(0.07f, 0.03f, 0.012f);
	/** How much lighter or darker than the painted skin. */
	FLinearColor Skin = FLinearColor::White;
	/** The class's hair, as its file name. */
	static const TCHAR* HairOf(FName HeroClass);

	FAshenPalette() = default;
	FAshenPalette(FName HeroClass, const TArray<FAshenItem>& Worn);
	/** Plain townsfolk: a colour for the coat, one for the rest, and the hair. */
	FAshenPalette(const FString& Cloth, const FString& Second, const FString& HairColour);
	/** The hero's own skin and hair, once shaped. */
	void Of(const FAshenPerson& Person);
	/** One of the twelve skins a hero may have. */
	void Skinned(int32 Which);
	/** The colours for a worn file, going by its name. */
	const FAshenDyes& For(const FString& File) const;
};
