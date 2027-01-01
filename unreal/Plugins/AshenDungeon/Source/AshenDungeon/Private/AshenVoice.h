#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USceneComponent;

/** What the game sounds like. A name with several takes ("step_snow") is given one of them at random. */
namespace AshenVoice
{
	/** One sound for the player's own ears. The same one twice within a twentieth of a second is heard once. */
	void Play(const UObject* World, const FString& Name, float Volume = 1.f);
	/** One heard from where it happens. Only so many go off at once: the rest would only be noise. */
	void PlayAt(const UObject* World, const FString& Name, const FVector& At, float Volume = 1.f);
	/** Which music goes on: camp, dungeon or boss. Asked for every frame; it changes over softly. */
	void Music(const UObject* World, const TCHAR* Name);
	/** The air of the place, under everything else: "town", "crypt". Asked for every frame. */
	void Air(const UObject* World, const TCHAR* Name);
	/** Something that goes on sounding where it stands: a fire, a fountain. */
	UAudioComponent* Loop(USceneComponent* On, const FString& Name, const FVector& At, float Volume, float Reach = 1500.f);
	/** For testing: what has been heard lately, newest last. */
	FString Heard();
}

/** The sound of going on foot: by what is walked on, and by what is worn. */
struct FAshenTread
{
	float Since = 0.f, Gone = 0.f;
	double Low[2] = { 0.0, 0.0 }, High[2] = { 0.0, 0.0 }, Last[2] = { 0.0, 0.0 };
	bool bAir = false;

	/** What lies under somebody's feet: stone, wood, grass, dirt, snow, sand or water. */
	static FName Under(const AActor* Who);
	/** The hero: the feet themselves say when. */
	void Walk(class ACharacter* Who, const TArray<FString>& Wearing, float DeltaTime);
	/** Anybody else, by how far they have gone. Heavy is one for a man. */
	void Pace(const AActor* Who, double Speed, float Stride, float Heavy, float Volume, float DeltaTime, bool bQuiet = false);
};
