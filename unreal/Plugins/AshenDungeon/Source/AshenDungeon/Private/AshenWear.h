#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMeshComponent;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;
struct FAshenPalette;

/** How a figure is dressed from the game's own body, hair and clothing files: for the hero and for the townsfolk alike. */
namespace AshenWear
{
	/** One of the figure's files with bones, or null. */
	USkeletalMesh* FindPart(const FString& Name);
	/** One without: some hair hangs from no bone of its own. */
	/** A hat, helm or mask of the later make: one rigid piece that goes with the head. A masked hood is a hood and a mask. */
	UStaticMesh* FindHat(const FString& Name);
	void PaintHat(class UStaticMeshComponent* Hat);
	TArray<FString> Masked(const TArray<FString>& Outfit);
	UStaticMesh* FindLoose(const FString& Name);
	/** Hair and beards in fine strands, which ride with the head as one piece. Null for what has none. */
	UStaticMesh* FindFine(const FString& Name);
	/** The name of a piece as cut for a woman, if there is such a cut; or the name itself. */
	FString Womans(const FString& Name);
	/** And back: colours and covers are told by the first cut's names. */
	FString Plain(const FString& Name);
	/** Gives a part its painted surface, with whatever the other pieces cover left out. */
	void Cover(UMeshComponent* Part, const FString& Name, const TArray<FString>& Outfit);
	/** The paint of a fine head or of fine hair: its own strands, eyes, freckles. Trait tells apart two with one face. */
	void PaintFine(UStaticMeshComponent* Piece, const FString& Name, int32 Trait);
	/** Hats are refitted on the head; false for what is worn as it comes. */
	bool HatFit(const FString& File, FTransform& Out);
	/** Hair stands a little off the head, and more so than the crop beneath it. */
	FTransform Swell(const FString& File, const FVector& HeadAt);
	/** Colours a part. */
	void Colour(UMeshComponent* Part, const FString& Name, const TArray<FString>& Outfit, const FAshenPalette& Palette);
}
