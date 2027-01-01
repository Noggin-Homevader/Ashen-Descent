#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"

/** Everything the Options window keeps: graphics, screen, sound, play, interface and keys. */
namespace AshenUi
{
	/** A vessel's liquid, from the light at its top to the dark at its foot. */
	struct FColour { const TCHAR* Key; const TCHAR* Name; const TCHAR* Light; const TCHAR* Body; const TCHAR* Deep; };
	inline const FColour Colours[] = {
		{ TEXT("crimson"), TEXT("Crimson"), TEXT("FF9A8A"), TEXT("D0201A"), TEXT("3A0306") },
		{ TEXT("azure"), TEXT("Azure"), TEXT("A8D8FF"), TEXT("2A6AE0"), TEXT("06123A") },
		{ TEXT("ember"), TEXT("Ember"), TEXT("FFD08A"), TEXT("E05A10"), TEXT("2E0C02") },
		{ TEXT("verdant"), TEXT("Verdant"), TEXT("C8FFA0"), TEXT("3AA83A"), TEXT("06200A") },
		{ TEXT("violet"), TEXT("Violet"), TEXT("E0C0FF"), TEXT("7A3AE0"), TEXT("160830") },
		{ TEXT("teal"), TEXT("Teal"), TEXT("A0FFF0"), TEXT("1AB0A0"), TEXT("032A26") },
		{ TEXT("gold"), TEXT("Gold"), TEXT("FFF0A8"), TEXT("E0A82A"), TEXT("3A2406") },
		{ TEXT("frost"), TEXT("Frost"), TEXT("FFFFFF"), TEXT("9AD0F0"), TEXT("1A3448") },
		{ TEXT("blood"), TEXT("Blood"), TEXT("FF7AA0"), TEXT("A0103A"), TEXT("220008") },
		{ TEXT("shadow"), TEXT("Shadow"), TEXT("C8B8E0"), TEXT("4A3A6A"), TEXT("0A0614") } };

	enum class ENumbers : uint8 { Amounts, Percent, Hidden };

	/** The vessels health and mana can be kept in. */
	inline const TCHAR* const Vessels[] = { TEXT("Globe"), TEXT("Flask"), TEXT("Vial"), TEXT("Crystal"), TEXT("Ring"), TEXT("Lantern"), TEXT("Hourglass") };
	inline const TCHAR* const Cursors[] = { TEXT("System"), TEXT("Ember"), TEXT("Bone"), TEXT("Frost"), TEXT("Shadow"), TEXT("Blood"), TEXT("Verdant") };
	inline const TCHAR* const Markers[] = { TEXT("Rune"), TEXT("Cross"), TEXT("Lock-on"), TEXT("Ring"), TEXT("Dot"), TEXT("Off") };
	struct FMarkerColour { const TCHAR* Name; const TCHAR* Code; };
	/** The first is the class's own. */
	inline const FMarkerColour MarkerColours[] = { { TEXT("Class"), TEXT("FFB347") }, { TEXT("Ember"), TEXT("FF8A3A") }, { TEXT("Gold"), TEXT("FFE27A") },
		{ TEXT("White"), TEXT("FFFFFF") }, { TEXT("Frost"), TEXT("9FE6FF") }, { TEXT("Crimson"), TEXT("FF5A4A") } };

	/** The parts of the screen that can be moved about. */
	enum class EPart : uint8 { Bar, Health, Mana, Map, Quests, Blessings, Hero, Foe, Count };
	inline const TCHAR* const PartNames[] = { TEXT("Skill bar"), TEXT("Health"), TEXT("Mana"), TEXT("Map"), TEXT("Quests"), TEXT("Blessings"), TEXT("Hero"), TEXT("Foe") };

	/** Something a key does. */
	struct FDeed { const TCHAR* Id; const TCHAR* Name; const TCHAR* Key; const TCHAR* Group; };
	inline const FDeed Deeds[] = {
		{ TEXT("up"), TEXT("Move forward"), TEXT("W"), TEXT("Movement") }, { TEXT("left"), TEXT("Move left"), TEXT("A"), TEXT("Movement") },
		{ TEXT("down"), TEXT("Move back"), TEXT("S"), TEXT("Movement") }, { TEXT("right"), TEXT("Move right"), TEXT("D"), TEXT("Movement") },
		{ TEXT("jump"), TEXT("Jump"), TEXT("SpaceBar"), TEXT("Movement") }, { TEXT("dodge"), TEXT("Dodge roll"), TEXT("LeftShift"), TEXT("Movement") },
		{ TEXT("attack"), TEXT("Attack"), TEXT("LeftMouseButton"), TEXT("Combat") }, { TEXT("block"), TEXT("Block"), TEXT("RightMouseButton"), TEXT("Combat") },
		{ TEXT("interact"), TEXT("Use, talk, open"), TEXT("F"), TEXT("Combat") }, { TEXT("autoatk"), TEXT("Auto attack on or off"), TEXT("R"), TEXT("Combat") },
		{ TEXT("aim"), TEXT("Skill aim"), TEXT("G"), TEXT("Combat") }, { TEXT("sheath"), TEXT("Sheathe or draw"), TEXT("Z"), TEXT("Combat") },
		{ TEXT("return"), TEXT("Read Return Scroll"), TEXT("T"), TEXT("Combat") },
		{ TEXT("s1"), TEXT("Skill 1"), TEXT("One"), TEXT("Skills and potions") }, { TEXT("s2"), TEXT("Skill 2"), TEXT("Two"), TEXT("Skills and potions") },
		{ TEXT("s3"), TEXT("Skill 3"), TEXT("Three"), TEXT("Skills and potions") }, { TEXT("s4"), TEXT("Skill 4"), TEXT("Four"), TEXT("Skills and potions") },
		{ TEXT("s5"), TEXT("Skill 5"), TEXT("Five"), TEXT("Skills and potions") }, { TEXT("s6"), TEXT("Skill 6"), TEXT("Six"), TEXT("Skills and potions") },
		{ TEXT("s7"), TEXT("Skill 7"), TEXT("Seven"), TEXT("Skills and potions") }, { TEXT("s8"), TEXT("Skill 8"), TEXT("Eight"), TEXT("Skills and potions") },
		{ TEXT("s9"), TEXT("Skill 9"), TEXT("Nine"), TEXT("Skills and potions") }, { TEXT("s10"), TEXT("Skill 10"), TEXT("Zero"), TEXT("Skills and potions") },
		{ TEXT("b1"), TEXT("Health potion"), TEXT("Q"), TEXT("Skills and potions") }, { TEXT("b2"), TEXT("Mana potion"), TEXT("E"), TEXT("Skills and potions") },
		{ TEXT("bag"), TEXT("Bag"), TEXT("B"), TEXT("Windows") }, { TEXT("gear"), TEXT("Gear"), TEXT("C"), TEXT("Windows") },
		{ TEXT("skills"), TEXT("Skills"), TEXT("K"), TEXT("Windows") }, { TEXT("quests"), TEXT("Quests"), TEXT("J"), TEXT("Windows") },
		{ TEXT("map"), TEXT("Large map"), TEXT("M"), TEXT("Windows") }, { TEXT("statp"), TEXT("Damage panel"), TEXT("V"), TEXT("Windows") },
		{ TEXT("pointer"), TEXT("Show the pointer (hold)"), TEXT("LeftAlt"), TEXT("Windows") }, { TEXT("options"), TEXT("Options"), TEXT("O"), TEXT("Windows") } };

	struct FChoices
	{
		int32 Health = 0;
		int32 Mana = 1;
		ENumbers Numbers = ENumbers::Amounts;
		int32 HealthVessel = 0;
		int32 ManaVessel = 0;
		/** How far back the camera rides, in centimetres: kept from one place to the next. */
		float Camera = 620.f;
		/** Loudness, 0 to 10, and whether either is on at all. */
		int32 Sound = 7;
		int32 Music = 5;
		/** Footsteps and what is worn; and the air, fires and water about the place. */
		int32 Feet = 6;
		int32 Around = 6;
		bool bSound = true;
		bool bMusic = true;

		/** 0 low to 3 ultra; below nothing, left as Unreal has it. */
		int32 Quality = -1;
		/** Gives up a little sharpness when the picture falls behind. */
		bool bSmooth = true;
		float View = 90.f;
		float Particles = 1.f;
		bool bShake = true;

		float Brightness = 1.f;
		float Sharpness = 1.f;
		bool bVSync = false;
		/** Pictures a second at most; nothing for no limit. */
		int32 Limit = 0;
		/** 0 full screen, 1 a window without edges, 2 a window. */
		int32 Window = 1;

		bool bAuto = false;
		/** How much monsters can take: 0 brisk, 1 steady, 2 as in A.D. */
		int32 Grit = 1;
		/** How hard the raids are: 0 measured, 1 hard, 2 merciless. */
		int32 Raids = 1;
		/** Skills go to the nearest foe, not where the camera looks. */
		bool bNearest = false;
		float Mouse = 1.f;
		bool bInvert = false;
		bool bLeftHanded = false;

		bool bDamage = true;
		bool bFloats = true;
		/** The book opens its cover and turns its pages. */
		bool bPages = true;
		bool bMap = true;
		bool bRoundMap = false;
		bool bClassColours = true;
		bool bHints = true;
		bool bSolid = false;
		float Size = 1.f;
		int32 Cursor = 1;
		int32 CursorSize = 1;
		int32 Marker = 0;
		int32 MarkerColour = 0;
		float MarkerSize = 1.f;
		FVector2f Moved[static_cast<int32>(EPart::Count)] = {};
		/** Keys that are not where they began. */
		TMap<FString, FString> Keys;
		/** The large map, until it is put away. Not kept. */
		bool bBigMap = false;

		/** Every kept setting in turn, for reading and for writing. */
		template <typename T> void Each(T&& Do)
		{
			Do(TEXT("Health"), Health); Do(TEXT("Mana"), Mana); Do(TEXT("HealthVessel"), HealthVessel); Do(TEXT("ManaVessel"), ManaVessel);
			Do(TEXT("Camera"), Camera); Do(TEXT("Sound"), Sound); Do(TEXT("Music"), Music); Do(TEXT("Feet"), Feet); Do(TEXT("Around"), Around); Do(TEXT("SoundOn"), bSound); Do(TEXT("MusicOn"), bMusic);
			Do(TEXT("Quality"), Quality); Do(TEXT("Smooth"), bSmooth); Do(TEXT("View"), View); Do(TEXT("Particles"), Particles); Do(TEXT("Shake"), bShake);
			Do(TEXT("Brightness"), Brightness); Do(TEXT("Sharpness"), Sharpness); Do(TEXT("VSync"), bVSync); Do(TEXT("Limit"), Limit); Do(TEXT("Window"), Window);
			Do(TEXT("Auto"), bAuto); Do(TEXT("Grit"), Grit); Do(TEXT("Raids"), Raids); Do(TEXT("Nearest"), bNearest); Do(TEXT("Mouse"), Mouse); Do(TEXT("Invert"), bInvert); Do(TEXT("LeftHanded"), bLeftHanded);
			Do(TEXT("Damage"), bDamage); Do(TEXT("Floats"), bFloats); Do(TEXT("Pages"), bPages); Do(TEXT("Map"), bMap); Do(TEXT("RoundMap"), bRoundMap); Do(TEXT("ClassColours"), bClassColours); Do(TEXT("Hints"), bHints);
			Do(TEXT("Solid"), bSolid); Do(TEXT("Size"), Size); Do(TEXT("Cursor"), Cursor); Do(TEXT("CursorSize"), CursorSize);
			Do(TEXT("Marker"), Marker); Do(TEXT("MarkerColour"), MarkerColour); Do(TEXT("MarkerSize"), MarkerSize);
			for (int32 Part = 0; Part < static_cast<int32>(EPart::Count); ++Part)
			{
				Do(*FString::Printf(TEXT("MovedX%d"), Part), Moved[Part].X);
				Do(*FString::Printf(TEXT("MovedY%d"), Part), Moved[Part].Y);
			}
		}
	};

	struct FReadOne
	{
		void operator()(const TCHAR* Key, int32& Value) const { GConfig->GetInt(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
		void operator()(const TCHAR* Key, float& Value) const { GConfig->GetFloat(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
		void operator()(const TCHAR* Key, bool& Value) const { GConfig->GetBool(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
	};
	struct FWriteOne
	{
		void operator()(const TCHAR* Key, int32& Value) const { GConfig->SetInt(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
		void operator()(const TCHAR* Key, float& Value) const { GConfig->SetFloat(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
		void operator()(const TCHAR* Key, bool& Value) const { GConfig->SetBool(TEXT("AshenDescent.Interface"), Key, Value, GGameUserSettingsIni); }
	};

	/** Kept with the computer's other settings, not in a hero's save. */
	inline FChoices& Choices()
	{
		static FChoices Kept;
		static bool bRead = false;
		if (!bRead && GConfig)
		{
			bRead = true;
			const TCHAR* Section = TEXT("AshenDescent.Interface");
			// A ring chosen before there were other vessels.
			bool bGlobe = true;
			if (GConfig->GetBool(Section, TEXT("Globe"), bGlobe, GGameUserSettingsIni) && !bGlobe)
			{
				Kept.HealthVessel = Kept.ManaVessel = 4;
			}
			Kept.Each(FReadOne());
			int32 Numbers = 0;
			GConfig->GetInt(Section, TEXT("Numbers"), Numbers, GGameUserSettingsIni);
			Kept.Numbers = static_cast<ENumbers>(FMath::Clamp(Numbers, 0, 2));
			for (const FDeed& Deed : Deeds)
			{
				FString Key;
				if (GConfig->GetString(Section, *(FString(TEXT("Key_")) + Deed.Id), Key, GGameUserSettingsIni) && !Key.IsEmpty() && FKey(*Key).IsValid())
				{
					Kept.Keys.Add(Deed.Id, Key);
				}
			}
			auto Within = [](int32& Value, int32 Many) { Value = FMath::Clamp(Value, 0, Many - 1); };
			Within(Kept.Health, UE_ARRAY_COUNT(Colours)); Within(Kept.Mana, UE_ARRAY_COUNT(Colours));
			Within(Kept.HealthVessel, UE_ARRAY_COUNT(Vessels)); Within(Kept.ManaVessel, UE_ARRAY_COUNT(Vessels));
			Within(Kept.Cursor, UE_ARRAY_COUNT(Cursors)); Within(Kept.CursorSize, 4); Within(Kept.Marker, UE_ARRAY_COUNT(Markers));
			Within(Kept.MarkerColour, UE_ARRAY_COUNT(MarkerColours)); Within(Kept.Window, 3); Within(Kept.Sound, 11); Within(Kept.Music, 11); Within(Kept.Feet, 11); Within(Kept.Grit, 3); Within(Kept.Around, 11);
			Kept.Quality = FMath::Clamp(Kept.Quality, -1, 3);
			Kept.Camera = FMath::Clamp(Kept.Camera, 220.f, 1100.f);
			Kept.View = FMath::Clamp(Kept.View, 65.f, 115.f);
			Kept.Particles = FMath::Clamp(Kept.Particles, 0.25f, 1.f);
			Kept.Brightness = FMath::Clamp(Kept.Brightness, 0.6f, 1.6f);
			Kept.Sharpness = FMath::Clamp(Kept.Sharpness, 0.5f, 1.f);
			Kept.Mouse = FMath::Clamp(Kept.Mouse, 0.3f, 3.f);
			Kept.Size = FMath::Clamp(Kept.Size, 0.7f, 1.35f);
			Kept.MarkerSize = FMath::Clamp(Kept.MarkerSize, 0.5f, 1.5f);
			for (FVector2f& Each : Kept.Moved)
			{
				Each.X = FMath::Clamp(Each.X, -1.f, 1.f);
				Each.Y = FMath::Clamp(Each.Y, -1.f, 1.f);
			}
		}
		return Kept;
	}

	inline void Save()
	{
		FChoices& Kept = Choices();
		const TCHAR* Section = TEXT("AshenDescent.Interface");
		Kept.Each(FWriteOne());
		GConfig->SetInt(Section, TEXT("Numbers"), static_cast<int32>(Kept.Numbers), GGameUserSettingsIni);
		for (const FDeed& Deed : Deeds)
		{
			const FString Name = FString(TEXT("Key_")) + Deed.Id;
			if (const FString* Key = Kept.Keys.Find(Deed.Id))
			{
				GConfig->SetString(Section, *Name, **Key, GGameUserSettingsIni);
			}
			else
			{
				GConfig->RemoveKey(Section, *Name, GGameUserSettingsIni);
			}
		}
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	inline FKey Began(const TCHAR* Id)
	{
		for (const FDeed& Deed : Deeds)
		{
			if (!FCString::Strcmp(Deed.Id, Id))
			{
				return FKey(Deed.Key);
			}
		}
		return FKey();
	}

	/** The key that does something now. */
	inline FKey KeyFor(const TCHAR* Id)
	{
		const FString* Moved = Choices().Keys.Find(Id);
		return Moved ? FKey(**Moved) : Began(Id);
	}

	/** A key's name, short enough for a plate. */
	inline FString KeyName(const FKey& Key)
	{
		return Key == EKeys::LeftMouseButton ? TEXT("Left click") : Key == EKeys::RightMouseButton ? TEXT("Right click") : Key == EKeys::MiddleMouseButton ? TEXT("Wheel click")
			: Key == EKeys::SpaceBar ? TEXT("Space") : Key == EKeys::LeftShift ? TEXT("Shift") : Key == EKeys::LeftControl ? TEXT("Ctrl") : Key == EKeys::LeftAlt ? TEXT("Alt")
			: *Key.GetDisplayName(false).ToString();
	}

	inline float Loud() { return Choices().bSound ? Choices().Sound / 10.f : 0.f; }
	inline float Steps() { return Choices().Feet / 10.f; }
	inline float Around() { return Choices().bSound ? Choices().Around / 10.f : 0.f; }
	inline float Tune() { return Choices().bMusic ? Choices().Music / 10.f : 0.f; }

	/** A class's own light and its darker companion, after A.D's themes. */
	inline FLinearColor ClassColour(FName HeroClass)
	{
		static const TMap<FName, const TCHAR*> Tones = { { TEXT("Warrior"), TEXT("E4E7EC") }, { TEXT("Paladin"), TEXT("F6D878") }, { TEXT("Rogue"), TEXT("C89AFF") },
			{ TEXT("Ranger"), TEXT("B0E07A") }, { TEXT("Mage"), TEXT("8AC8FF") }, { TEXT("Necromancer"), TEXT("B4F0B8") }, { TEXT("Shaman"), TEXT("7AE0D0") } };
		const TCHAR* const* Found = Tones.Find(HeroClass);
		return FLinearColor(FColor::FromHex(Found ? *Found : TEXT("FFB347")));
	}

	/** Puts the picture settings to work. */
	void ApplyPicture();
	/** Puts the chosen pointer in the hand. */
	void ApplyCursor(const UObject* World);
}
