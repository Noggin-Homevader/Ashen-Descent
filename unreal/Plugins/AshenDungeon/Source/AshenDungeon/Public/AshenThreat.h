#pragma once

#include "CoreMinimal.h"

/** Who the monsters are angry with, and how angry. A tank's blows count for more, and a taunt outdoes everybody. */
namespace AshenThreat
{
	/** Who is truly acting, when a companion's blow is dealt in the hero's name. */
	ASHENDUNGEON_API TWeakObjectPtr<AActor>& Doing();
	struct FDoes
	{
		TWeakObjectPtr<AActor> Was;
		explicit FDoes(AActor* Who) : Was(Doing()) { Doing() = Who; }
		~FDoes() { Doing() = Was; }
	};
	/** How much anger a point of damage raises from this one. */
	ASHENDUNGEON_API float Provokes(const AActor* Who);
	/** How many heroes are on the field, and how much stronger what they face is for it. */
	ASHENDUNGEON_API int32 Company(const UObject* World);
	ASHENDUNGEON_API float CompanyHealth(const UObject* World);
	ASHENDUNGEON_API float CompanyHarm(const UObject* World);
}
