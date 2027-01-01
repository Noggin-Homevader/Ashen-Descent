#pragma once

#include "CoreMinimal.h"
#include "AshenRaid.h"
#include "AshenChart.h"
#include "AshenMeter.h"
#include "AshenSave.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

class UTexture2D;

/** One slot of the skill bar as it stands this frame. */
struct FAshenHudSkill
{
	FName Id;
	FString Name;
	int32 Cost = 0;
	float Left = 0.f;
	float Cooldown = 1.f;
};

/** Everything the screen shows during play. The hero's kit fills it in every frame. */
struct FAshenHudState
{
	FString Hero, Weapon, Prompt, Toast, Keys;
	int32 Gold = 0, HealthPotions = 0, ManaPotions = 0;
	double Health = 0.0, MaxHealth = 1.0, Mana = 0.0, MaxMana = 1.0;
	float Shield = 0.f;
	int32 Level = 1, SkillPoints = 0;
	/** How far to the next level, 0 to 1. */
	float Experience = 0.f;
	TArray<FAshenHudSkill> Skills;

	/** The map of the place, and where on it the hero stands. */
	TSharedPtr<FAshenChart> Chart;
	FVector2D At = FVector2D::ZeroVector;
	FString MapName;
	FString MapNote;
	float Facing = 0.f;
	int32 Combo = 0;
	float Gauge = 0.f;
	FString GaugeName;
	bool bGauge = true;
	bool Sheathed = false;
	struct FBuff { FName Skill; FString Name, Sign; float Left = 0.f, Whole = 1.f; bool bGood = true; };
	TArray<FBuff> Buffs;
	/** Numbers over the fight: where on the screen, 0 to 1 each way, and how far each has got. */
	struct FNumber { FVector2f At; FString Text; FLinearColor Hue; float Size, Age, Aside; };
	TArray<FNumber> Numbers;
	bool bInTown = false;
	bool bRaid = false;
	/** Names over whoever is near: nearest first, so that the rest make way for them. */
	struct FPlate { FVector2f At; FString Text; FLinearColor Hue; float Near; float Chant = -1.f; FString Spell; float Stagger = -1.f; int32 Mark = 0; float Threat = -1.f; FString MarkName; };
	TArray<FPlate> Plates;
	struct FTask { FString Title, Goal; int32 Done = 0, Need = 1; };
	TArray<FTask> Quests;
	/** What was just come by. */
	TArray<UAshenGame::FGot> Got;
	FString Foe;
	FLinearColor FoeColour = FLinearColor::White;
	float FoeHealth = 0.f;
	/** The raid boss being fought. */
	FAshenBossView Boss;
	FName HeroClass;
	/** Reading a scroll or mining: how far along. */
	float Bar = -1.f;
	/** Work of the hands: its trade, the level of it, its colour, and a line of advice. */
	FString WorkTrade, BarUnder;
	int32 WorkLevel = 0;
	FColor WorkHue = FColor(0x6A, 0xB0, 0xFF);
	/** Fishing: 1 waiting, 2 a bite, 3 bringing it in; and where the light, its width and the hook are. */
	int32 Angling = 0;
	bool bRichWater = false;
	float FishZone = 0.5f, FishWide = 0.15f, FishPos = 0.35f;
	FString BarName;
	FLinearColor BarHue = FLinearColor(0.32f, 0.63f, 1.f);
};

/** One emblem to press, with its key. */
class SAshenEmblem : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenEmblem) : _Which(0) {}
		SLATE_ARGUMENT(int32, Which)
		SLATE_ARGUMENT(FString, Key)
		SLATE_ARGUMENT(FString, Name)
		SLATE_EVENT(FSimpleDelegate, OnPress)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(64.0, 64.0); }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	int32 Which = 0;
	FString Key, Name;
	FSimpleDelegate OnPress;
};

/** The two emblems at the foot of the screen on the right: the Folio, and the settings. */
class SAshenCorner : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenCorner) {}
		SLATE_EVENT(FSimpleDelegate, OnFolio)
		SLATE_EVENT(FSimpleDelegate, OnSettings)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args);

private:
	FSimpleDelegate OnFolio, OnSettings;
};

/** The game's skill bar, potion belt and health and mana, along the bottom of the screen. */
class SAshenHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAshenHud) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);
	void Show(const FAshenHudState& NewState);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100.0, 100.0); }

private:
	/** Has the skill's picture ready. */
	void Learn(FName Skill);
	FAshenHudState State;
	/** The game's own painted icons: the two potions, the heart and the drop. */
	TArray<FSlateBrush> Icons;
	/** One for each skill that has been on the bar. */
	TMap<FName, TSharedPtr<FSlateBrush>> SkillIcons;
};
