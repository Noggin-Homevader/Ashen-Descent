#include "AshenScreen.h"

#include "AshenData.h"
#include "AshenFloor.h"
#include "AshenSave.h"
#include "AshenStyle.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FLinearColor RarityColor(int32 Rarity)
	{
		const FLinearColor Colors[] = { FLinearColor(0.75f, 0.72f, 0.65f), FLinearColor(0.25f, 0.5f, 1.f),
			FLinearColor(0.9f, 0.7f, 0.1f), FLinearColor(1.f, 0.35f, 0.05f) };
		return Colors[FMath::Clamp(Rarity, 0, 3)];
	}

	FLinearColor Hex(const TCHAR* Code)
	{
		return FLinearColor(FColor::FromHex(Code));
	}

	const FLinearColor Ember = Hex(TEXT("E8C070"));
	const FLinearColor Dim = Hex(TEXT("9A8C76"));

	// The leather and gilt of the book.
	const FSlateBrush* CoverBrush()
	{
		static const FSlateRoundedBoxBrush Brush(Hex(TEXT("4A1D12")), 14.f, Hex(TEXT("B8893C")), 2.f);
		return &Brush;
	}
	const FSlateBrush* PageBrush()
	{
		static const FSlateRoundedBoxBrush Brush(Hex(TEXT("24180F")), 8.f, Hex(TEXT("5A4128")), 1.5f);
		return &Brush;
	}
	const FSlateBrush* RowBrush()
	{
		static const FSlateRoundedBoxBrush Brush(Hex(TEXT("1A1210")), 8.f, Hex(TEXT("5A4128")), 1.5f);
		return &Brush;
	}
	const FSlateBrush* ButtonBrush(bool bLit)
	{
		static const FSlateRoundedBoxBrush Still(Hex(TEXT("8A3A14")), 7.f, Hex(TEXT("E8C070")), 1.5f);
		static const FSlateRoundedBoxBrush Over(Hex(TEXT("B4541E")), 7.f, Hex(TEXT("FFE4A0")), 2.f);
		return bLit ? &Over : &Still;
	}

	/** The picture of the piece a line of text starts with, where there is one. */
	const FSlateBrush* ItemBrush(const FString& Text)
	{
		static TMap<FString, TSharedPtr<FSlateBrush>> Brushes;
		static TArray<TStrongObjectPtr<UTexture2D>> Textures;
		int32 End = Text.Len();
		for (const TCHAR* Stop : { TEXT("  "), TEXT(" ("), TEXT(","), TEXT(":") })
		{
			const int32 At = Text.Find(Stop);
			End = At != INDEX_NONE ? FMath::Min(End, At) : End;
		}
		FString Key;
		for (const TCHAR Letter : Text.Left(End))
		{
			if (FChar::IsAlnum(Letter))
			{
				Key.AppendChar(Letter);
			}
		}
		TSharedPtr<FSlateBrush>& Brush = Brushes.FindOrAdd(Key);
		if (!Brush.IsValid())
		{
			Brush = MakeShared<FSlateBrush>();
			Brush->ImageSize = FVector2D(34.0, 34.0);
			Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
			const FString Path = FString::Printf(TEXT("/Game/AshenDescent/UI/Items/%s.%s"), *Key, *Key);
			if (UTexture2D* Texture = Key.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				Textures.Emplace(Texture);
				Brush->SetResourceObject(Texture);
				Brush->DrawAs = ESlateBrushDrawType::Image;
			}
		}
		return Brush->DrawAs == ESlateBrushDrawType::Image ? Brush.Get() : nullptr;
	}
}

void SAshenScreen::Construct(const FArguments& Args)
{
	Game = Args._Game;
	Page = Args._Page;
	OnClose = Args._OnClose;
	OnChanged = Args._OnChanged;
	OnEnter = Args._OnEnter;

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(860.f)
			.MaxDesiredHeight(640.f)
			[
				SNew(SBorder)
				.BorderImage(CoverBrush())
				.Padding(10.f)
				[
					SNew(SBorder)
					.BorderImage(PageBrush())
					.Padding(20.f)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							SAssignNew(Body, SVerticalBox)
						]
					]
				]
			]
		]
	];
	Rebuild();
}

FReply SAshenScreen::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (CanClose() && (Event.GetKey() == EKeys::I || Event.GetKey() == EKeys::O || Event.GetKey() == EKeys::R || Event.GetKey() == EKeys::Tab))
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

bool SAshenScreen::CanClose() const
{
	// The character screen stays until somebody has been picked.
	return Page != EAshenPage::Heroes || (Game.IsValid() && Game->HasChosen());
}

void SAshenScreen::Rebuild()
{
	Body->ClearChildren();
	if (!Game.IsValid())
	{
		return;
	}
	switch (Page)
	{
	case EAshenPage::Heroes: BuildHeroes(); break;
	case EAshenPage::Merchant: BuildMerchant(); break;
	case EAshenPage::Stash: BuildStash(); break;
	// The gear page is the book.
	case EAshenPage::Gear: break;
	case EAshenPage::Gate: BuildGate(); break;
	case EAshenPage::Kennel: BuildKennel(); break;
	case EAshenPage::Options: break;
	}
	if (CanClose())
	{
		Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 16.f, 0.f, 0.f)
		[
			MakeButton(TEXT("Close  [I]"), [this] { OnClose.ExecuteIfBound(); })
		];
	}
}

TSharedRef<SWidget> SAshenScreen::MakeButton(const FString& Label, TFunction<void()> Action)
{
	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(FMargin(0.f))
		.Cursor(EMouseCursor::Hand)
		.OnClicked_Lambda([Action]
		{
			Action();
			return FReply::Handled();
		});
	const TWeakPtr<SButton> Weak = Button;
	Button->SetContent(
		SNew(SBorder)
		.BorderImage_Lambda([Weak]() { const TSharedPtr<SButton> Pinned = Weak.Pin(); return ButtonBrush(Pinned.IsValid() && Pinned->IsHovered()); })
		.Padding(FMargin(14.f, 5.f))
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(AshenStyle::Font(Label, true, 11))
		]);
	return Button;
}

void SAshenScreen::Heading(const FString& Text)
{
	Body->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 10.f)
	[
		SNew(STextBlock).Text(FText::FromString(TEXT("◇   ") + Text + TEXT("   ◇"))).Font(AshenStyle::Font(TEXT("◇"), true, 18))
		.ColorAndOpacity(Ember)
	];
}

void SAshenScreen::Line(const FString& Text, const FLinearColor& Color)
{
	Body->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 3.f)
	[
		SNew(STextBlock).Text(FText::FromString(Text)).Font(AshenStyle::Font(true, 12))
		.ColorAndOpacity(Color).AutoWrapText(true)
	];
}

void SAshenScreen::Row(const FString& Text, const FLinearColor& Color, const FString& Button, TFunction<void()> Action)
{
	TSharedRef<SHorizontalBox> Inside = SNew(SHorizontalBox);
	if (const FSlateBrush* Picture = ItemBrush(Text))
	{
		Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
		[
			SNew(SBox).WidthOverride(34.f).HeightOverride(34.f)[SNew(SImage).Image(Picture)]
		];
	}
	Inside->AddSlot().FillWidth(1.f).VAlign(VAlign_Center)
	[
		SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
		.ColorAndOpacity(Color).AutoWrapText(true)
	];
	Inside->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
	[
		MakeButton(Button, Action)
	];
	Body->AddSlot().AutoHeight().Padding(0.f, 2.f)
	[
		SNew(SBorder).BorderImage(RowBrush()).Padding(FMargin(10.f, 5.f))[Inside]
	];
}

void SAshenScreen::BuildHeroes()
{
	Heading(TEXT("Choose your hero"));
	for (int32 Slot = 0; Slot < UAshenGame::SlotCount; ++Slot)
	{
		const FAshenCharacter& Who = Game->Account().Heroes[Slot];
		if (Who.Used)
		{
			Row(FString::Printf(TEXT("Slot %d:  %s the %s    deepest floor %d    %d Cinders"), Slot + 1, *Who.Name,
				*AshenStyle::Said(Who.HeroClass), Who.DeepestFloor, Who.Gold), FLinearColor::White, TEXT("Play"), [this, Slot]
			{
				Game->SelectHero(Slot);
				OnChanged.ExecuteIfBound();
				OnClose.ExecuteIfBound();
			});
			Row(TEXT(""), Dim, Deleting == Slot ? TEXT("Click again to delete for good") : TEXT("Delete"), [this, Slot]
			{
				if (Deleting == Slot)
				{
					Game->DeleteHero(Slot);
					Deleting = INDEX_NONE;
					OnChanged.ExecuteIfBound();
				}
				else
				{
					Deleting = Slot;
				}
				Rebuild();
			});
		}
		else if (Creating != Slot)
		{
			Row(FString::Printf(TEXT("Slot %d:  empty"), Slot + 1), Dim, TEXT("New hero"), [this, Slot]
			{
				Creating = Slot;
				Rebuild();
			});
		}
		else
		{
			Line(FString::Printf(TEXT("Slot %d:  type a name if you like, then pick a class"), Slot + 1), Ember);
			Body->AddSlot().AutoHeight().Padding(0.f, 4.f)
			[
				SAssignNew(NameBox, SEditableTextBox).HintText(FText::FromString(TEXT("Name")))
			];
			TArray<FName> Names;
			TArray<FAshenClassRow> Classes;
			AshenData::Rows(TEXT("DT_Classes"), Names, Classes);
			for (int32 Index = 0; Index < Names.Num(); ++Index)
			{
				const FName HeroClass = Names[Index];
				Row(AshenStyle::Said(HeroClass) + TEXT(":  ") + Classes[Index].Description, FLinearColor::White, TEXT("Choose"), [this, Slot, HeroClass]
				{
					const FString Name = NameBox.IsValid() ? NameBox->GetText().ToString() : FString();
					if (Game->CreateHero(Slot, HeroClass, Name))
					{
						Creating = INDEX_NONE;
						OnChanged.ExecuteIfBound();
						OnClose.ExecuteIfBound();
					}
				});
			}
		}
	}
}

void SAshenScreen::BuildMerchant()
{
	FAshenCharacter& Who = Game->Hero();
	const FAshenTownRow Town = AshenData::Row<FAshenTownRow>(TEXT("DT_Towns"), FName(*FString::Printf(TEXT("T%d"), Game->TownIndex() % 6)));
	Heading(FString::Printf(TEXT("%s, %s        your Cinders: %d"), *Town.Merchant, *Town.ShopName, Who.Gold));

	Line(TEXT("Potions  (Q drinks health, E drinks mana)"), Ember);
	for (const FName Potion : { FName(TEXT("hp0")), FName(TEXT("mp0")), FName(TEXT("hp")), FName(TEXT("mp")), FName(TEXT("hp2")), FName(TEXT("mp2")) })
	{
		const FAshenShopItemRow Item = AshenData::Row<FAshenShopItemRow>(TEXT("DT_ShopItems"), Potion);
		Row(FString::Printf(TEXT("%s    %d Cinders    (you have %d)"), *Item.DisplayName, Item.Price, Who.Potions.FindRef(Potion)),
			Who.Gold >= Item.Price ? FLinearColor::White : Dim, TEXT("Buy"), [this, Potion]
		{
			Game->BuyPotion(Potion);
			Rebuild();
		});
	}

	Line(TEXT("For sale"), Ember);
	for (int32 Index = 0; Index < Game->Stock.Num(); ++Index)
	{
		const FAshenItem& Item = Game->Stock[Index];
		Row(FString::Printf(TEXT("%s    %d Cinders"), *Item.Describe(), Item.Price),
			Who.Gold >= Item.Price ? RarityColor(Item.Rarity) : Dim, TEXT("Buy"), [this, Index]
		{
			Game->BuyStock(Index);
			Rebuild();
		});
	}

	Line(TEXT("Sell from your bag"), Ember);
	for (int32 Index = 0; Index < Who.Bag.Num(); ++Index)
	{
		const FAshenItem& Item = Who.Bag[Index];
		Row(Item.Describe(), RarityColor(Item.Rarity), FString::Printf(TEXT("Sell for %d"), FMath::Max(1, Item.Price / 4)), [this, Index]
		{
			Game->Sell(Index);
			Rebuild();
		});
	}
}

void SAshenScreen::BuildStash()
{
	const FAshenCharacter& Who = Game->Hero();
	const TArray<FAshenItem>& Stash = Game->Account().Stash;
	Heading(FString::Printf(TEXT("Stash  (shared by all your heroes)    %d / %d"), Stash.Num(), UAshenGame::StashSize));
	if (Game->CurrentSlot() == INDEX_NONE)
	{
		Line(TEXT("Choose a saved hero to use the stash."), Dim);
		return;
	}
	for (int32 Index = 0; Index < Stash.Num(); ++Index)
	{
		Row(Stash[Index].Describe(), RarityColor(Stash[Index].Rarity), TEXT("Take"), [this, Index]
		{
			Game->Withdraw(Index);
			Rebuild();
		});
	}
	Line(FString::Printf(TEXT("Your bag    %d / %d"), Who.Bag.Num(), Game->BagSpace()), Ember);
	for (int32 Index = 0; Index < Who.Bag.Num(); ++Index)
	{
		Row(Who.Bag[Index].Describe(), RarityColor(Who.Bag[Index].Rarity), TEXT("Store"), [this, Index]
		{
			Game->Deposit(Index);
			Rebuild();
		});
	}
}

void SAshenScreen::BuildGate()
{
	const int32 Deepest = Game->Hero().DeepestFloor;
	Heading(TEXT("The descent"));
	Row(TEXT("Floor 1"), FLinearColor::White, TEXT("Enter"), [this] { OnEnter.ExecuteIfBound(1); });
	// Checkpoints stand where the towns do.
	for (int32 Floor = 5; Floor < Deepest; ++Floor)
	{
		// Those that lie just past a town: the fifth, the Guardian's, and the one after him.
		if (!AAshenFloor::TownAfter(Floor - 1))
		{
			continue;
		}
		Row(FString::Printf(TEXT("Floor %d, %s"), Floor, Floor % 10 == 0 ? TEXT("the Guardian") : TEXT("checkpoint")), FLinearColor::White, TEXT("Enter"), [this, Floor] { OnEnter.ExecuteIfBound(Floor); });
	}
	if (Deepest > 1)
	{
		Row(FString::Printf(TEXT("Floor %d, %s"), Deepest, Deepest % 10 == 0 ? TEXT("where the Guardian waits") : TEXT("the way on")), Ember, TEXT("Enter"), [this, Deepest] { OnEnter.ExecuteIfBound(Deepest); });
	}
}

void SAshenScreen::BuildKennel()
{
	Heading(TEXT("Kennel"));
	const FName Now = Game->CompanionKind();
	if (Game->Hero().HeroClass == TEXT("Necromancer"))
	{
		Line(TEXT("Your abomination already follows you."), Ember);
		return;
	}
	if (Game->Hero().HeroClass != TEXT("Ranger"))
	{
		Line(TEXT("Only Rangers keep a companion."), Dim);
		return;
	}
	for (const FName Pet : { FName(TEXT("wolf")), FName(TEXT("lynx")), FName(TEXT("bear")) })
	{
		const FAshenPetRow Info = AshenData::Row<FAshenPetRow>(TEXT("DT_Pets"), Pet);
		Row(Info.DisplayName + TEXT(":  ") + Info.Description, Now == Pet ? Ember : FLinearColor::White,
			Now == Pet ? TEXT("With you") : TEXT("Take"), [this, Pet]
		{
			Game->ChoosePet(Pet);
			OnChanged.ExecuteIfBound();
			Rebuild();
		});
	}
}
