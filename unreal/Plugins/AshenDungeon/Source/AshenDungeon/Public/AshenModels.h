#pragma once

#include "CoreMinimal.h"

class USceneComponent;
class UStaticMesh;

/** The web game's monster models. They have no skeletons yet, so they stand as they were sculpted. */
namespace AshenModels
{
	/**
	 * Stands the named model on Feet, a height relative to Parent, facing the way Parent does.
	 * Returns what it hung there; empty when the model is not imported.
	 */
	ASHENDUNGEON_API TArray<USceneComponent*> Wear(USceneComponent* Parent, const TCHAR* Model, float Feet, float Scale);

	/** One of the models exported from the game file (weapons, shields, scenery), or null. */
	ASHENDUNGEON_API UStaticMesh* Pack(const TCHAR* Group, const TCHAR* Name);

	/** The model that stands for a race, or null where the game's files have none. */
	ASHENDUNGEON_API const TCHAR* ForRace(FName Race);
}
