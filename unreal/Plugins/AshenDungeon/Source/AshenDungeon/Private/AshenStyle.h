#pragma once

#include "CoreMinimal.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

/** The lettering shared by the book and the other screens. */
namespace AshenStyle
{
	/** One of A.D's own faces, or nothing when its file is not there. */
	inline const FString& Face(bool bBold)
	{
		auto Find = [](const TCHAR* Name) { const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir() / TEXT("AshenDungeon/Resources/Fonts") / Name); return FPaths::FileExists(File) ? File : FString(); };
		static const FString Heavy = Find(TEXT("Almendra-Bold.ttf")), Light = Find(TEXT("Almendra-Regular.ttf"));
		return bBold ? Heavy : Light;
	}

	/** Headings and names are set in Almendra, as they are in A.D; small print keeps a plain face that can be read. */
	inline FSlateFontInfo Font(bool bBold, int32 Size)
	{
		if (Size >= (bBold ? 10 : 13) && !Face(bBold).IsEmpty())
		{
			PRAGMA_DISABLE_DEPRECATION_WARNINGS
			// It is cut small for its size.
			return FSlateFontInfo(Face(bBold), FMath::RoundToInt(Size * 1.16f + 0.5f));
			PRAGMA_ENABLE_DEPRECATION_WARNINGS
		}
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	/** A name kept as a key, as it is said on screen: a finished game forgets how such names were written. */
	inline FString Said(const FString& Name)
	{
		FString Is = Name;
		if (!Is.IsEmpty())
		{
			Is[0] = FChar::ToUpper(Is[0]);
		}
		return Is;
	}
	inline FString Said(FName Name) { return Said(Name.ToString()); }

	/** The same, unless the words hold signs such as crossed swords, which those faces cannot draw. */
	inline FSlateFontInfo Font(const FString& Text, bool bBold, int32 Size)
	{
		static const FString Signs = TEXT("C:/Windows/Fonts/seguisym.ttf");
		static const bool bHave = FPaths::FileExists(Signs);
		for (const TCHAR Letter : Text)
		{
			if (Letter >= 0x2100 && bHave)
			{
				PRAGMA_DISABLE_DEPRECATION_WARNINGS
				return FSlateFontInfo(Signs, Size);
				PRAGMA_ENABLE_DEPRECATION_WARNINGS
			}
		}
		return Font(bBold, Size);
	}
}
