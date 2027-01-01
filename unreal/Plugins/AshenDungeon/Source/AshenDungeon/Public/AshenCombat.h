#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;
class UStaticMeshComponent;

/** Access to the variables of the Blueprint combat characters, which C++ cannot see at compile time. */
namespace AshenCombat
{
	ASHENDUNGEON_API double GetNumber(const AActor* Actor, const TCHAR* Name, double Fallback = 0.0);
	ASHENDUNGEON_API void SetNumber(AActor* Actor, const TCHAR* Name, double Value);
	ASHENDUNGEON_API bool IsAlive(const AActor* Actor);

	/** Damages the hero unless it is dodging; a block or a shield soaks some or all of it. */
	ASHENDUNGEON_API void Hurt(AActor* Target, float Damage, AActor* Causer);

	/** Damages an enemy. */
	ASHENDUNGEON_API void Damage(AActor* Enemy, float Amount, AActor* Causer);

	/** Living enemies of Hero whose centre is within Radius of Centre on the ground; a radius of 0 means all. */
	ASHENDUNGEON_API TArray<ACharacter*> EnemiesNear(const AActor* Hero, const FVector& Centre, float Radius);

	/** The body that can be struck: a box turned as its owner is turned, as long, broad and high as what is seen. */
	struct FHull { FTransform Space; FVector Middle, Half; };
	ASHENDUNGEON_API FHull HullOf(const AActor* Actor);
	/** The nearest place on a body to a point, and how far off it is: over the ground, or in all directions. */
	ASHENDUNGEON_API FVector Nearest(const AActor* Actor, const FVector& To);
	ASHENDUNGEON_API float Gap(const AActor* Actor, const FVector& From);
	/** How near something flying from one place to the other passes to a body; nothing when it goes through. */
	ASHENDUNGEON_API float Miss(const AActor* Actor, const FVector& From, const FVector& To);
	/** Whether any of a body lies within this many degrees either side of straight ahead. */
	ASHENDUNGEON_API bool Before(const AActor* Hero, const AActor* Body, float Degrees);

	/** How much nearer than its middle a huge enemy can be struck: nothing for the ordinary. */
	ASHENDUNGEON_API float Girth(const AActor* Actor);

	/** What somebody weighs in kilogrammes: a bat is nothing, a golem is a house. Armour and shields count. */
	ASHENDUNGEON_API float WeightOf(const AActor* Actor);

	/** Pushes somebody along the ground. Speed is what the blow would give a man of ninety kilogrammes; the light go further, the heavy hardly at all.
	 *  Only a great blow on something light takes it off its feet. */
	ASHENDUNGEON_API void Shove(AActor* Target, const FVector& Way, float Speed);

	/** The push of an enemy's blow on the hero, from what each of them weighs and how hard it swung. Returns the speed given. */
	ASHENDUNGEON_API float ShoveFrom(AActor* Attacker, AActor* Hero, float Swing);

	/** Colours a primitive shape. */
	ASHENDUNGEON_API void Tint(UStaticMeshComponent* Mesh, const FLinearColor& Color);
}
