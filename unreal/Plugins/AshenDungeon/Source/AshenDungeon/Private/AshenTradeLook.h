#pragma once

#include "CoreMinimal.h"
#include "AshenSave.h"

/** Colours and looks shared by the two files the shops' window is written in. */
namespace AshenTradeLook
{
	inline FLinearColor Hex(const TCHAR* Code, float Alpha = 1.f)
	{
		FLinearColor Color(FColor::FromHex(Code));
		Color.A = Alpha;
		return Color;
	}
	inline const FLinearColor Gold = Hex(TEXT("F0C860")), Plain = Hex(TEXT("F0E4CC")), Dim = Hex(TEXT("A8967A")), Good = Hex(TEXT("7CDE8A")), Bad = Hex(TEXT("E8685C")), Well = Hex(TEXT("140D08")),
		Line = Hex(TEXT("5A4428")), Gilt = Hex(TEXT("C8A050")), Ember = Hex(TEXT("B4501C"));
	inline const TCHAR* RarityNames[] = { TEXT("Common"), TEXT("Magic"), TEXT("Rare"), TEXT("Legendary") };

	inline FLinearColor RarityColor(int32 Rarity)
	{
		const TCHAR* Codes[] = { TEXT("D8D0C0"), TEXT("5C9CFF"), TEXT("E8C23C"), TEXT("FF8A2A") };
		return Hex(Codes[FMath::Clamp(Rarity, 0, 3)]);
	}
	inline FLinearColor ElementColor(FName Element)
	{
		const FAshenMaterial* Mote = UAshenGame::MaterialOf(UAshenGame::MoteOf(Element));
		return Mote ? Hex(Mote->Colour) : Plain;
	}
}
using namespace AshenTradeLook;
