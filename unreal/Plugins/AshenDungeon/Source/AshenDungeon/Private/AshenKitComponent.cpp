#include "AshenKitComponent.h"
#include "AshenThreat.h"
#include "AshenStyle.h"
#include "AshenKin.h"
#include "AshenMeter.h"

#include "AshenRaid.h"
#include "AshenAura.h"

#include "AshenHeroBody.h"
#include "AshenHud.h"
#include "AshenRelics.h"
#include "AshenWild.h"
#include "AshenZone.h"
#include "AshenFloor.h"
#include "AshenMirror.h"
#include "AshenTrade.h"
#include "AshenFolio.h"
#include "AshenModels.h"

#include "AshenCombat.h"
#include "AshenMonster.h"
#include "AshenPet.h"
#include "AshenSave.h"
#include "AshenShop.h"
#include "AshenScreen.h"
#include "AshenTown.h"
#include "AshenSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/IConsoleManager.h"
#include "Camera/CameraComponent.h"
#include "AshenUiOptions.h"
#include "AshenRanks.h"
#include "AshenVoice.h"
#include "AshenWarMap.h"
#include "Camera/CameraActor.h"
#include "AshenStage.h"
#include "AshenTitle.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "AshenSkillActors.h"
#include "AshenCourt.h"
#include "AshenSigil.h"
#include "AshenSparks.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Algo/Find.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "UObject/UnrealType.h"

namespace
{
	// Seconds into a swing animation at normal speed.
	constexpr float StrikeAt = 0.3f;
	constexpr float ChainAt = 0.45f;
	constexpr float SwingEnds = 0.6f;

	void SetHealthBar(AActor* Hero)
	{
		const FObjectProperty* Property = FindFProperty<FObjectProperty>(Hero->GetClass(), TEXT("Life Bar Widget"));
		UObject* Widget = Property ? Property->GetObjectPropertyValue_InContainer(Hero) : nullptr;
		UFunction* Function = Widget ? Widget->FindFunction(TEXT("Set Life Percentage")) : nullptr;
		if (!Function)
		{
			return;
		}
		TArray<uint8> Parameters;
		Parameters.SetNumZeroed(Function->ParmsSize);
		for (TFieldIterator<FNumericProperty> It(Function); It; ++It)
		{
			It->SetFloatingPointPropertyValue(It->ContainerPtrToValuePtr<void>(Parameters.GetData()),
				AshenCombat::GetNumber(Hero, TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0), 1.0));
			break;
		}
		Widget->ProcessEvent(Function, Parameters.GetData());
	}
}

UAshenKitComponent::UAshenKitComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UAshenKitComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadTables();
	HeroBody = NewObject<UAshenHeroBody>(GetOwner());
	HeroBody->RegisterComponent();
	HeroBody->Build();
}

void UAshenKitComponent::LoadTables()
{
	AshenData::Rows(TEXT("DT_GameWeapons"), WeaponNames, Weapons);
	if (Weapons.IsEmpty())
	{
		// Without its table the hero still has a sword.
		WeaponNames.Add(TEXT("Longsword"));
		Weapons.AddDefaulted_GetRef().SwingAnimations.Add(TEXT("A_Sword1"));
	}
	// The bow and the crossbow, which the game's table does not list.
	auto Shoots = [this](const TCHAR* Name, const TCHAR* Says, float Damage, float Speed, float Knockback, float Blocked)
	{
		if (!WeaponNames.Contains(FName(Name)))
		{
			WeaponNames.Add(Name);
			FAshenWeaponRow& Row = Weapons.AddDefaulted_GetRef();
			Row.DisplayName = Says;
			Row.Damage = Damage;
			Row.Speed = Speed;
			Row.Reach = 2000.f;
			Row.Arc = 11.f;
			Row.Knockback = Knockback;
			Row.ShotSpeed = 3400.f;
			Row.BlockedShare = Blocked;
			Row.SwingAnimations = { TEXT("A_Staff1"), TEXT("A_Staff1"), TEXT("A_Staff1") };
		}
	};
	Shoots(TEXT("Bow"), TEXT("Bow: draw and loose"), 1.35f, 0.85f, 120.f, 0.3f);
	Shoots(TEXT("Crossbow"), TEXT("Crossbow: heavy bolts"), 2.1f, 0.62f, 380.f, 0.4f);
	HeroStats = AshenData::Row<FAshenCombatantRow>(TEXT("DT_GameCombatants"), TEXT("Hero"));
}

void UAshenKitComponent::BindInput()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	UEnhancedInputComponent* Input = Hero ? Cast<UEnhancedInputComponent>(Hero->InputComponent) : nullptr;
	if (!Input || !Controller || !Controller->GetLocalPlayer())
	{
		return;
	}
	UEnhancedInputLocalPlayerSubsystem* Subsystem = Controller->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (!Subsystem)
	{
		return;
	}

	BindKeys(Input, Subsystem);
	WalkSpeed = Hero->GetCharacterMovement()->MaxWalkSpeed;
	SetWeapon(Weapon);
	RefreshHero(true);
	// Arriving in town for the first time, pick who to play.
	const UAshenGame* Game = UAshenGame::Get(this);
	if (Game && !Game->HasChosen() && UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()))
	{
		OpenDoor(static_cast<int32>(EAshenDoor::Title));
	}
	else
	{
		if (APlayerController* Player = Cast<APlayerController>(Hero->GetController()); Player && Player->PlayerCameraManager)
		{
			Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black);
		}
		if (UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()))
		{
			if (GetWorld()->URL.HasOption(TEXT("Door=")))
			{
				bReady = true;
				OpenDoor(FCString::Atoi(GetWorld()->URL.GetOption(TEXT("Door="), TEXT("0"))));
				return;
			}
			FString Under;
			const FString Home = AAshenTown::NameOf(UAshenGame::Get(this) ? UAshenGame::Get(this)->TownIndex() : 0, &Under);
			ShowCard(Home, Under);
			if (const int32 Next = FCString::Atoi(GetWorld()->URL.GetOption(TEXT("Next="), TEXT("0"))); Next > 0)
			{
				const FString Rest = Next % 10 == 0 ? TEXT("Camp before the boss: prepare!") : Next % 10 == 5 ? TEXT("Checkpoint: rest, resupply and prepare for the deeper floors.") : TEXT("The Guardian is behind you: rest up.");
				Tell(FString::Printf(TEXT("%s The gate leads down to floor %d."), *Rest, Next), 12.f);
			}
		}
		else if (!GetWorld()->URL.HasOption(TEXT("Raid")))
		{
			const int32 Floor = FMath::Max(FCString::Atoi(GetWorld()->URL.GetOption(TEXT("Floor="), TEXT("1"))), 1);
			ShowCard(FString::Printf(TEXT("Floor %d"), Floor), Floor % 10 == 0 ? TEXT("something great waits below") : FAshenWild::Of(Floor) ? FAshenWild::Of(Floor)->Name : FAshenZone::Of(Floor).Name);
		}
	}
	// Home again: new notices, new wares, and the guild's gift.
	if (UAshenGame* Mine = UAshenGame::Get(this); Mine && UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()))
	{
		Mine->Restock();
		Mine->PostQuests();
		if (Mine->GuildRank() >= 3)
		{
			++Mine->Hero().Potions.FindOrAdd(TEXT("hp2"));
		}
	}
	bReady = true;
}

void UAshenKitComponent::BindKeys(UEnhancedInputComponent* Input, UEnhancedInputLocalPlayerSubsystem* Subsystem)
{
	Mapping = NewObject<UInputMappingContext>(this);
	auto Add = [this](std::initializer_list<FKey> Keys)
	{
		UInputAction* Action = NewObject<UInputAction>(this);
		Actions.Add(Action);
		for (const FKey& Key : Keys)
		{
			Mapping->MapKey(Action, Key);
		}
		return Action;
	};

	// A higher priority than the game's own keys, so the mouse buttons no longer start the unarmed attacks.
	using AshenUi::KeyFor;
	Input->BindAction(Add({ KeyFor(TEXT("attack")), EKeys::Gamepad_FaceButton_Left }), ETriggerEvent::Started, this, &UAshenKitComponent::Attack);
	UInputAction* Block = Add({ KeyFor(TEXT("block")), EKeys::Gamepad_LeftShoulder });
	Input->BindAction(Block, ETriggerEvent::Started, this, &UAshenKitComponent::StartBlock);
	Input->BindAction(Block, ETriggerEvent::Completed, this, &UAshenKitComponent::StopBlock);
	Input->BindAction(Block, ETriggerEvent::Canceled, this, &UAshenKitComponent::StopBlock);

	const TCHAR* SkillKeys[] = { TEXT("s1"), TEXT("s2"), TEXT("s3"), TEXT("s4"), TEXT("s5"), TEXT("s6"), TEXT("s7"), TEXT("s8"), TEXT("s9"), TEXT("s10") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SkillKeys); ++Index)
	{
		Input->BindAction(Add({ KeyFor(SkillKeys[Index]) }), ETriggerEvent::Started, this, &UAshenKitComponent::SkillKey, Index);
	}
	Input->BindAction(Add({ EKeys::MouseScrollUp }), ETriggerEvent::Started, this, &UAshenKitComponent::ZoomKey, -1);
	Input->BindAction(Add({ EKeys::MouseScrollDown }), ETriggerEvent::Started, this, &UAshenKitComponent::ZoomKey, 1);

	Input->BindAction(Add({ KeyFor(TEXT("interact")), EKeys::Gamepad_FaceButton_Top }), ETriggerEvent::Started, this, &UAshenKitComponent::Interact);
	Input->BindAction(Add({ KeyFor(TEXT("bag")), EKeys::I, EKeys::Tab }), ETriggerEvent::Started, this, &UAshenKitComponent::ToggleGear);
	Input->BindAction(Add({ KeyFor(TEXT("gear")) }), ETriggerEvent::Started, this, &UAshenKitComponent::OpenBook, 0);
	Input->BindAction(Add({ KeyFor(TEXT("skills")) }), ETriggerEvent::Started, this, &UAshenKitComponent::OpenBook, 2);
	Input->BindAction(Add({ KeyFor(TEXT("sheath")) }), ETriggerEvent::Started, this, &UAshenKitComponent::ToggleSheath);
	Input->BindAction(Add({ KeyFor(TEXT("quests")) }), ETriggerEvent::Started, this, &UAshenKitComponent::OpenBook, 3);
	Input->BindAction(Add({ KeyFor(TEXT("return")) }), ETriggerEvent::Started, this, &UAshenKitComponent::ReturnToTown);
	Input->BindAction(Add({ KeyFor(TEXT("options")) }), ETriggerEvent::Started, this, &UAshenKitComponent::OpenPage, static_cast<int32>(EAshenPage::Options));
	Input->BindAction(Add({ KeyFor(TEXT("b1")) }), ETriggerEvent::Started, this, &UAshenKitComponent::DrinkHealth);
	Input->BindAction(Add({ KeyFor(TEXT("b2")) }), ETriggerEvent::Started, this, &UAshenKitComponent::DrinkMana);
	Input->BindAction(Add({ KeyFor(TEXT("autoatk")) }), ETriggerEvent::Started, this, &UAshenKitComponent::Flip, 0);
	Input->BindAction(Add({ KeyFor(TEXT("aim")) }), ETriggerEvent::Started, this, &UAshenKitComponent::Flip, 1);
	Input->BindAction(Add({ KeyFor(TEXT("map")) }), ETriggerEvent::Started, this, &UAshenKitComponent::Flip, 2);
	UInputAction* Pointer = Add({ KeyFor(TEXT("pointer")) });
	Input->BindAction(Pointer, ETriggerEvent::Started, this, &UAshenKitComponent::FreePointer);
	Input->BindAction(Pointer, ETriggerEvent::Completed, this, &UAshenKitComponent::KeepPointer);
	Input->BindAction(Pointer, ETriggerEvent::Canceled, this, &UAshenKitComponent::KeepPointer);
	Input->BindAction(Add({ KeyFor(TEXT("statp")) }), ETriggerEvent::Started, this, &UAshenKitComponent::Flip, 3);
	MoveKeys(Subsystem);
	AshenUi::ApplyPicture();
	AshenUi::ApplyCursor(this);

	Subsystem->AddMappingContext(Mapping, 10);
	KeysAddedTo = Subsystem;
}

void UAshenKitComponent::RefreshHero(bool bRestore)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Game)
	{
		return;
	}
	const FAshenTotals Gear = Game->Totals();
	const double Health = Game->BaseHealth() + Gear.Health;
	const double Mana = Game->BaseMana() + Gear.Mana;
	const double Now = bRestore ? Health : FMath::Min(AshenCombat::GetNumber(Hero, TEXT("Current HP"), Health), Health);
	AshenCombat::SetNumber(Hero, TEXT("Max HP"), Health);
	AshenCombat::SetNumber(Hero, TEXT("Current HP"), Now);
	AshenCombat::SetNumber(Hero, TEXT("MaxMana"), Mana);
	AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), bRestore ? Mana : FMath::Min(AshenCombat::GetNumber(Hero, TEXT("CurrentMana"), Mana), Mana));
	SetHealthBar(Hero);
	RefreshPet();

	SetBlocking(false);
	GearSpeed = Gear.Speed;
	UpdateSpeed();

	if (HeroBody)
	{
		HeroBody->Dress(Game->Hero().Worn, Game->Hero().HeroClass, &Game->Hero().Person);
		// While the book is open the world stands still, and new clothes would hang in their resting shape.
		if (GetWorld()->IsPaused())
		{
			HeroBody->TickComponent(0.f, LEVELTICK_All, nullptr);
		}
	}

	// A shield comes from the off-hand slot, and only Warriors and Paladins carry one.
	const FAshenItem* Off = Game->WornIn(TEXT("Offhand"));
	bShieldEquipped = Off && !Off->Second && (Off->Class == TEXT("Warrior") || Off->Class == TEXT("Paladin"));
	const FAshenItem* Held_ = Game->WornIn(TEXT("Weapon"));
	if (Held_ && WeaponNames.Contains(Held_->Model))
	{
		SetWeapon(WeaponNames.IndexOfByKey(Held_->Model));
	}
}

void UAshenKitComponent::RefreshPet()
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Game)
	{
		return;
	}
	const FName Kind = Game->CompanionKind();
	if (IsValid(Pet) && Pet->Kind == Kind)
	{
		return;
	}
	if (IsValid(Pet))
	{
		Pet->Destroy();
		Pet = nullptr;
	}
	if (!Kind.IsNone())
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Pet = GetWorld()->SpawnActor<AAshenPet>(Hero->GetActorLocation() - Hero->GetActorForwardVector() * 120.f, Hero->GetActorRotation(), Parameters);
		if (Pet)
		{
			Pet->Setup(Kind);
		}
	}
}

float UAshenKitComponent::WithGear(float Damage) const
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game)
	{
		return Damage;
	}
	const FAshenTotals Gear = Game->Totals();
	Damage *= (1.f + (Gear.Damage + Buff(TEXT("dmg")) + Game->DishGives(TEXT("dmg"))) / 100.f) * (Empowered > 0.f ? 1.5f : 1.f);
	const bool bTelling = FMath::FRand() * 100.f < Gear.Crit + Buff(TEXT("crt"));
	FAshenMeter::Of().bCrit = bTelling;
	return bTelling ? Damage * (2.f + Gear.CritDamage / 100.f) : Damage;
}

void UAshenKitComponent::FreePointer()
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (Controller && !Screen.IsValid())
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Controller->SetInputMode(Mode);
		Controller->SetShowMouseCursor(true);
		Controller->SetIgnoreLookInput(true);
	}
}

void UAshenKitComponent::KeepPointer()
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (!Controller)
	{
		return;
	}
	Controller->ResetIgnoreLookInput();
	if (!Screen.IsValid())
	{
		Controller->SetShowMouseCursor(false);
		Controller->SetInputMode(FInputModeGameOnly());
	}
}

void UAshenKitComponent::Flip(int32 What)
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	switch (What)
	{
	case 0: Now.bAuto = !Now.bAuto; Say(Now.bAuto ? TEXT("Auto attack on") : TEXT("Auto attack off")); break;
	case 1: Now.bNearest = !Now.bNearest; Say(Now.bNearest ? TEXT("Skills go to the nearest foe") : TEXT("Skills go where you look")); break;
	case 2: Now.bBigMap = !Now.bBigMap; AshenVoice::Play(this, TEXT("page"), 0.6f); return;
	default: Now.bDamage = !Now.bDamage; break;
	}
	AshenUi::Save();
}

void UAshenKitComponent::MoveKeys(UEnhancedInputLocalPlayerSubsystem* Subsystem)
{
	// Walking, jumping and rolling belong to the template's own keys: copies of those stand in, with the chosen keys.
	for (const TCHAR* Path : { TEXT("/Game/Input/IMC_Default.IMC_Default"), TEXT("/Game/Variant_Combat/Input/IMC_Combat.IMC_Combat") })
	{
		UInputMappingContext* Own = LoadObject<UInputMappingContext>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Own)
		{
			continue;
		}
		TObjectPtr<UInputMappingContext>& Stand = Moved.FindOrAdd(Own);
		int32 Rank = 0;
		const bool bHad = Subsystem->HasMappingContext(Own, Rank);
		if (!bHad && !(Stand && Subsystem->HasMappingContext(Stand, Rank)))
		{
			continue;
		}
		if (Stand)
		{
			Subsystem->RemoveMappingContext(Stand);
			Stand = nullptr;
		}
		bool bAny = false;
		UInputMappingContext* Copy = DuplicateObject<UInputMappingContext>(Own, this);
		for (int32 Index = 0; Index < Copy->GetMappings().Num(); ++Index)
		{
			FEnhancedActionKeyMapping& Each = Copy->GetMapping(Index);
			for (const TCHAR* Id : { TEXT("up"), TEXT("left"), TEXT("down"), TEXT("right"), TEXT("jump"), TEXT("dodge") })
			{
				if (Each.Key == AshenUi::Began(Id) && AshenUi::KeyFor(Id) != Each.Key)
				{
					Each.Key = AshenUi::KeyFor(Id);
					bAny = true;
					break;
				}
			}
		}
		if (bAny)
		{
			Subsystem->RemoveMappingContext(Own);
			Subsystem->AddMappingContext(Copy, Rank);
			Stand = Copy;
		}
		else if (!bHad)
		{
			Subsystem->AddMappingContext(Own, Rank);
		}
	}
}

void UAshenKitComponent::Rekey()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UEnhancedInputComponent* Input = Hero ? Cast<UEnhancedInputComponent>(Hero->InputComponent) : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = KeysAddedTo.Get(); Subsystem && Input && Mapping)
	{
		Input->ClearBindingsForObject(this);
		Subsystem->RemoveMappingContext(Mapping);
		Actions.Reset();
		BindKeys(Input, Subsystem);
	}
}

namespace
{
	struct FTryOne
	{
		const FString& Name;
		float To;
		void operator()(const TCHAR* Key, int32& Value) const { if (Name == Key) { Value = FMath::RoundToInt(To); } }
		void operator()(const TCHAR* Key, float& Value) const { if (Name == Key) { Value = To; } }
		void operator()(const TCHAR* Key, bool& Value) const { if (Name == Key) { Value = To > 0.5f; } }
	};
}

void UAshenKitComponent::TryOption(const FString& Name, float Value, const FString& Key)
{
	AshenUi::FChoices& Now = AshenUi::Choices();
	if (!Key.IsEmpty())
	{
		Now.Keys.Add(Name, Key);
		Rekey();
		return;
	}
	Now.Each(FTryOne{ Name, Value });
	AshenUi::ApplyPicture();
	AshenUi::ApplyCursor(this);
	RefreshHero(false);
}

void UAshenKitComponent::OpenOptions(int32 Tab)
{
	const bool bTown = UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()) != nullptr;
	ShowScreen(SNew(SAshenSettings)
		.Game(UAshenGame::Get(this))
		.Tab(Tab)
		.Below(!bTown)
		.OnClose(FSimpleDelegate::CreateWeakLambda(this, [this] { CloseScreen(); }))
		.OnChanged(FSimpleDelegate::CreateWeakLambda(this, [this] { RefreshHero(false); }))
		.OnKeys(FSimpleDelegate::CreateWeakLambda(this, [this] { Rekey(); }))
		.OnArrange(FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			ShowScreen(SNew(SAshenArrange).OnClose(FSimpleDelegate::CreateWeakLambda(this, [this] { OpenOptions(4); })));
		}))
		.OnLeave(FAshenLeaveTo::CreateWeakLambda(this, [this, bTown](int32 To)
		{
			if (UAshenGame* Mine = UAshenGame::Get(this))
			{
				Mine->Save();
			}
			CloseScreen();
			const ACharacter* Hero = Cast<ACharacter>(GetOwner());
			if (To == 2)
			{
				UKismetSystemLibrary::QuitGame(this, Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr, EQuitPreference::Quit, false);
				return;
			}
			const EAshenDoor Door = To == 0 ? EAshenDoor::Vault : EAshenDoor::Title;
			if (bTown)
			{
				OpenDoor(static_cast<int32>(Door));
				return;
			}
			// The heroes are chosen in town: go there, and straight to them.
			UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenTown"), true, FString::Printf(TEXT("Door=%d"), static_cast<int32>(Door)));
		})));
}

void UAshenKitComponent::OpenPage(int32 Page)
{
	if (Page == static_cast<int32>(EAshenPage::Options))
	{
		OpenOptions(0);
		return;
	}
	// The bag and gear are chapters of the book now.
	if (Page == static_cast<int32>(EAshenPage::Gear))
	{
		OpenFolio(static_cast<int32>(EAshenChapter::Satchel));
		return;
	}
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game)
	{
		return;
	}
	if (Page == static_cast<int32>(EAshenPage::Heroes))
	{
		OpenDoor(static_cast<int32>(EAshenDoor::Vault));
		return;
	}
	if (Page >= AshenTradePage)
	{
		ShowScreen(SNew(SAshenTrade)
			.Game(Game)
			.Open(OpenAt)
			.Shop(Page == AshenWarPage ? FName(TEXT("war")) : !OpenShop.IsNone() ? OpenShop : IsValid(Inside) ? Inside->Shop : FName(TEXT("smi")))
			.Keeper(Page == AshenWarPage ? FString() : IsValid(Inside) ? Inside->Keeper : FString())
			.Title(Page == AshenWarPage ? FString(TEXT("The War Table of Caldrath")) : !OpenShop.IsNone() ? (OpenShop == TEXT("craft") ? FString(TEXT("The Artisans' Court")) : FString(TEXT("The Lantern Market"))) : IsValid(Inside) ? Inside->Title : FString())
			.Quote(!OpenShop.IsNone() && Page != AshenWarPage ? (OpenShop == TEXT("craft") ? FString(TEXT("Whatever you can do with your hands, there is a place for it here.")) : FString(TEXT("\"Something for the pot?\""))) : Page == AshenWarPage ? FString(TEXT("Some things under the world are too large for a dungeon. They have fields of their own.")) : IsValid(Inside) ? Inside->Quote : FString())
			.OnRaid(FAshenGoRaid::CreateWeakLambda(this, [this](FName To, int32 Tier) { EnterRaid(To, Tier); }))
			.OnClose(FSimpleDelegate::CreateWeakLambda(this, [this, bMap = Page == AshenWarPage && IsValid(TableEye)] { if (bMap) { OpenWarMap(); } else { CloseScreen(); } }))
			.OnChanged(FSimpleDelegate::CreateWeakLambda(this, [this] { RefreshHero(false); })));
		OpenAt.Reset();
		OpenShop = NAME_None;
		return;
	}
	ShowScreen(SNew(SAshenScreen)
		.Game(Game)
		.Page(static_cast<EAshenPage>(Page))
		.OnClose(FSimpleDelegate::CreateWeakLambda(this, [this] { CloseScreen(); }))
		.OnChanged(FSimpleDelegate::CreateWeakLambda(this, [this] { RefreshHero(false); }))
		.OnEnter(FAshenEnterDungeon::CreateWeakLambda(this, [this](int32 Floor) { EnterDungeon(Floor); })));
}

void UAshenKitComponent::ShowDoor(int32 Door, const FAshenPerson& Person, FName Calling)
{
	if (!Opening.IsValid())
	{
		OpenDoor(Door);
	}
	if (Opening.IsValid())
	{
		if (Door == static_cast<int32>(EAshenDoor::Calling))
		{
			Opening->SetPerson(Person);
			Opening->PickCalling(Calling);
		}
		else
		{
			Opening->Go(static_cast<EAshenDoor>(Door));
			Opening->SetPerson(Person);
		}
	}
}

void UAshenKitComponent::OpenDoor(int32 Door)
{
	UAshenGame* Game = UAshenGame::Get(this);
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (!Game || !Controller)
	{
		return;
	}
	if (!IsValid(Stage))
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// High over the town, inside its own dark hangings.
		Stage = GetWorld()->SpawnActor<AAshenStage>(FVector(0.f, 0.f, 26000.f), FRotator::ZeroRotator, How);
	}
	const TSharedRef<SAshenTitle> Made = SNew(SAshenTitle)
		.Game(Game)
		.Door(static_cast<EAshenDoor>(Door))
		.OnFigure(FAshenShowFigure::CreateWeakLambda(this, [this](EAshenDoor At, const FAshenPerson& Person, FName Calling) { ShowFigure(static_cast<int32>(At), Person, Calling); }))
		.OnTurn(FAshenTurnFigure::CreateWeakLambda(this, [this](float By) { GetOwner()->AddActorWorldRotation(FRotator(0.f, -0.45f * By, 0.f)); }))
		.OnNear(FAshenTurnFigure::CreateWeakLambda(this, [this](float Near) { if (IsValid(Stage)) { Stage->Look(Near > 0.5f, 0.36f); } }))
		.OnBegin(FSimpleDelegate::CreateWeakLambda(this, [this] { LeaveStage(true); }))
		.OnLeave(FSimpleDelegate::CreateWeakLambda(this, [this] { LeaveStage(false); }));
	ShowScreen(Made);
	Opening = Made;
	// The hero has to breathe and turn while they are looked at.
	Controller->SetPause(false);
	if (IsValid(Stage))
	{
		Stage->Look(false, 0.36f);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Hero->SetActorLocationAndRotation(Stage->Mark() + FVector(0.f, 0.f, Hero->GetSimpleCollisionHalfHeight() + 2.f), FRotator(0.f, 8.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Controller->SetViewTarget(Stage);
	}
	if (IsValid(Pet))
	{
		Pet->Destroy();
		Pet = nullptr;
	}
	if (Hud.IsValid())
	{
		Hud->SetVisibility(EVisibility::Collapsed);
	}
}

void UAshenKitComponent::ShowFigure(int32 Door, const FAshenPerson& Person, FName Calling)
{
	if (!HeroBody)
	{
		return;
	}
	const EAshenDoor At = static_cast<EAshenDoor>(Door);
	bBare = At == EAshenDoor::Person || At == EAshenDoor::Calling;
	if (At == EAshenDoor::Person)
	{
		HeroBody->Dress(TArray<FAshenItem>(), TEXT("Plain"), &Person);
	}
	else if (At == EAshenDoor::Calling)
	{
		// The first piece their class has for every place.
		const FAshenPathRow Path = AshenData::Row<FAshenPathRow>(TEXT("DT_Paths"), Calling);
		TArray<FName> Names;
		TArray<FAshenItemBaseRow> Bases;
		AshenData::Rows(TEXT("DT_ItemBases"), Names, Bases);
		TArray<FAshenItem> Suit;
		// Each calling of a class shows a different one of its suits.
		int32 Skip = 0;
		TArray<FName> Callings;
		TArray<FAshenPathRow> Paths;
		AshenData::Rows(TEXT("DT_Paths"), Callings, Paths);
		for (int32 Index = 0; Index < Callings.Num() && Callings[Index] != Calling; ++Index)
		{
			Skip += Paths[Index].HeroClass == Path.HeroClass ? 1 : 0;
		}
		for (const TCHAR* Slot_ : { TEXT("Armor"), TEXT("Shoulder"), TEXT("Hands"), TEXT("Legs"), TEXT("Feet") })
		{
			TArray<const FAshenItemBaseRow*> Fits;
			for (const FAshenItemBaseRow& Base : Bases)
			{
				if (Base.HeroClass == Path.HeroClass && Base.Slot == Slot_ && Base.ItemName != TEXT("Cloth Shirt"))
				{
					Fits.Add(&Base);
				}
			}
			if (Fits.Num())
			{
				FAshenItem& Item = Suit.AddDefaulted_GetRef();
				Item.Name = Item.Base = Fits[Skip % Fits.Num()]->ItemName;
				Item.Slot = Slot_;
				Item.Class = Path.HeroClass;
			}
		}
		HeroBody->Dress(Suit, Path.HeroClass, &Person);
	}
	for (UStaticMeshComponent* Piece : WeaponPieces)
	{
		Piece->SetVisibility(!bBare);
	}
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Pieces : { &ShieldPieces, &Carried, &Strings })
	{
		for (UStaticMeshComponent* Piece : *Pieces)
		{
			Piece->SetVisibility(!bBare);
		}
	}
}

void UAshenKitComponent::LeaveStage(bool bBegin)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	bBare = false;
	Opening.Reset();
	CloseScreen();
	RefreshHero(bBegin);
	SetWeapon(Weapon);
	ToastLeft = 0.f;
	if (Controller)
	{
		if (const AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass())))
		{
			const FTransform Start = Town->Arrival(Hero->GetSimpleCollisionHalfHeight());
			Hero->SetActorLocationAndRotation(Start.GetLocation(), Start.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
			Controller->SetControlRotation(FRotator(-8.f, 0.f, 0.f));
			FString Under;
			const FString Home = AAshenTown::NameOf(UAshenGame::Get(this) ? UAshenGame::Get(this)->TownIndex() : 0, &Under);
			ShowCard(Home, Under);
			if (const UAshenGame* Mine = UAshenGame::Get(this); Mine && const_cast<UAshenGame*>(Mine)->Hero().Kills == 0)
			{
				Tell(TEXT("The Dungeon Gate is at the far end of town. F opens doors."), 14.f);
			}
		}
		Controller->SetViewTarget(Hero);
		if (Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.2f, FLinearColor::Black);
		}
	}
	if (IsValid(Pet))
	{
		Pet->SetActorLocation(Hero->GetActorLocation() - FVector(150.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (IsValid(Stage))
	{
		Stage->Destroy();
		Stage = nullptr;
	}
	if (Hud.IsValid())
	{
		Hud->SetVisibility(EVisibility::HitTestInvisible);
	}
}

void UAshenKitComponent::ShowCard(const FString& Heading, const FString& Under)
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}
	if (Card.IsValid())
	{
		Viewport->RemoveViewportWidgetContent(Card.ToSharedRef());
	}
	Card = SNew(SAshenCard).Heading(Heading).Under(Under);
	Viewport->AddViewportWidgetContent(Card.ToSharedRef(), 8);
}

void UAshenKitComponent::OpenFolio(int32 Chapter)
{
	if (Chapter >= 10)
	{
		// The bag, at one of its tabs.
		SAshenFolio::LastTab() = Chapter / 10;
		Chapter = 1;
	}
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game)
	{
		return;
	}
	Lesson(Chapter == 1 ? 4 : Chapter == 2 ? 9 : 30);
	// The hero stands for their picture while the book is open.
	CloseScreen();
	Mirror = GetWorld()->SpawnActor<AAshenMirror>(GetOwner()->GetActorLocation(), GetOwner()->GetActorRotation());
	if (Mirror)
	{
		Mirror->Watch(Cast<ACharacter>(GetOwner()));
	}
	ShowScreen(SNew(SAshenFolio)
		.Game(Game)
		.Mirror(Mirror)
		.Chapter(static_cast<EAshenChapter>(FMath::Clamp(Chapter, 0, 4)))
		.InTown(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()) != nullptr)
		.OnClose(FSimpleDelegate::CreateWeakLambda(this, [this] { CloseScreen(); }))
		.OnChanged(FSimpleDelegate::CreateWeakLambda(this, [this] { RefreshHero(false); })));
}

void UAshenKitComponent::ShowScreen(TSharedRef<SWidget> Widget)
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Controller || !Viewport)
	{
		return;
	}
	AAshenMirror* Kept = Mirror;
	Mirror = nullptr;
	CloseScreen();
	Mirror = Kept;
	SetBlocking(false);
	Screen = Widget;
	// Loot messages would draw over the page.
	if (GEngine)
	{
		GEngine->ClearOnScreenDebugMessages();
		GAreScreenMessagesEnabled = false;
	}
	Viewport->AddViewportWidgetContent(Widget, 10);

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Screen);
	Controller->SetInputMode(Mode);
	Controller->SetShowMouseCursor(true);
	Controller->SetPause(true);
}

void UAshenKitComponent::CloseScreen()
{
	if (IsValid(Mirror))
	{
		Mirror->Destroy();
	}
	Mirror = nullptr;
	if (!Screen.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Screen.ToSharedRef());
	}
	Screen.Reset();
	if (!bKeepTable)
	{
		LeaveTable();
	}
	GAreScreenMessagesEnabled = true;
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr)
	{
		Controller->SetPause(false);
		Controller->SetInputMode(FInputModeGameOnly());
		Controller->SetShowMouseCursor(false);
	}
}

void UAshenKitComponent::OpenWarMap()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()));
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Controller || !Town || !Game)
	{
		return;
	}
	if (!IsValid(TableEye))
	{
		SAshenWarMap::Over = FVector2D::ZeroVector;
		SAshenWarMap::High = 300.f;
		TableEye = GetWorld()->SpawnActor<ACameraActor>();
		UCameraComponent* Lens = TableEye->GetCameraComponent();
		Lens->SetFieldOfView(60.f);
		Lens->bConstrainAspectRatio = false;
		if (const UCameraComponent* Own = Hero->FindComponentByClass<UCameraComponent>())
		{
			Lens->PostProcessSettings = Own->PostProcessSettings;
		}
		Town->PlaceEye(TableEye, SAshenWarMap::Over, SAshenWarMap::High);
		Town->ShowLettering(false);
		Hero->GetCharacterMovement()->StopMovementImmediately();
		Controller->SetViewTargetWithBlend(TableEye, 0.7f, VTBlend_Cubic);
		AshenVoice::Play(this, TEXT("page"), 0.7f);
	}
	// Nobody leans into the picture.
	Hero->SetActorHiddenInGame(true);
	if (Hud.IsValid())
	{
		Hud->SetVisibility(EVisibility::Collapsed);
	}
	bKeepTable = true;
	ShowScreen(SNew(SAshenWarMap)
		.Game(Game)
		.Town(Town)
		.Eye(TableEye)
		.OnPlan(FAshenPlan::CreateWeakLambda(this, [this](FName Raid)
		{
			const FAshenRaidDef* Def = FAshenRaidDef::Of(Raid);
			OpenAt = Def ? FString(Def->Name) : FString();
			bKeepTable = true;
			OpenPage(AshenWarPage);
			bKeepTable = false;
		}))
		.OnClose(FSimpleDelegate::CreateWeakLambda(this, [this] { CloseScreen(); })));
	bKeepTable = false;
	// The camera has to go on moving; nothing in town means any harm.
	Controller->SetPause(false);
}

void UAshenKitComponent::LeaveTable()
{
	if (!IsValid(TableEye))
	{
		return;
	}
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (Hero)
	{
		Hero->SetActorHiddenInGame(false);
		if (APlayerController* Controller = Cast<APlayerController>(Hero->GetController()))
		{
			Controller->SetViewTargetWithBlend(Hero, 0.5f, VTBlend_Cubic);
		}
	}
	if (Hud.IsValid())
	{
		Hud->SetVisibility(EVisibility::HitTestInvisible);
	}
	if (AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass())))
	{
		Town->LiftPiece(NAME_None, 10.f);
		Town->ShowLettering(true);
	}
	TableEye->SetLifeSpan(1.f);
	TableEye = nullptr;
}

FString UAshenKitComponent::TablePoke(const FString& What)
{
	return SAshenWarMap::Poke(What);
}

FString UAshenKitComponent::Heard() const
{
	return AshenVoice::Heard();
}

void UAshenKitComponent::Interact()
{
	if (PushFor >= 2.2f && ShownPrompt.IsEmpty() && StepFree())
	{
		return;
	}
	if (Crossing >= 0.f || Descending >= 0.f)
	{
		return;
	}
	const FVector Here = GetOwner()->GetActorLocation();
	if (Angling > 0)
	{
		PullLine();
		return;
	}
	if (IsValid(Inside))
	{
		if (const AAshenShop::FBench* Bench = Inside->BenchAt(Here))
		{
			// A bench opens its own page.
			Inside->Greet();
			if (Bench->Tab == TEXT("Stash"))
			{
				OpenPage(static_cast<int32>(EAshenPage::Stash));
				return;
			}
			if (Bench->Tab == TEXT("Rest"))
			{
				if (UAshenGame* Mine = UAshenGame::Get(this))
				{
					Say(Mine->Rest());
					AshenCombat::SetNumber(GetOwner(), TEXT("Current HP"), AshenCombat::GetNumber(GetOwner(), TEXT("Max HP")));
					AshenCombat::SetNumber(GetOwner(), TEXT("CurrentMana"), AshenCombat::GetNumber(GetOwner(), TEXT("MaxMana")));
				}
				return;
			}
			OpenAt = Bench->Tab;
			OpenPage(AshenTradePage);
			return;
		}
		if (Inside->AtCounter(Here))
		{
			Inside->Greet();
			// The bank keeps the stash; every other keeper has a window of their own.
			OpenPage(Inside->Business == 2 ? 2 : AshenTradePage);
		}
		else if (Inside->AtDoor(Here))
		{
			StepThrough(NAME_None);
		}
		return;
	}
	if (AAshenRaid* Field = Raid())
	{
		Field->Use(Here);
		return;
	}
	if (AAshenFloor* Below = Floor())
	{
		// A gate, a vein to mine or somebody lost.
		if (Below->Use(Here))
		{
			Gathering = 0.f;
			WorkFor = 0.f;
			CourtPlace = INDEX_NONE;
			Working_ = Below->WorkKind(WorkName, WorkGives, WorkRank);
			if (Working_ >= 0 && Working_ <= 2)
			{
				static const TCHAR* Tools[] = { TEXT("tool_pick"), TEXT("tool_hatchet"), TEXT("tool_sickle") };
				TakeTool(Tools[Working_]);
			}
			return;
		}
		if (Below->Prompt(Here).IsEmpty())
		{
			CastLine();
		}
		return;
	}
	const AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()));
	const int32 Station = Town ? Town->StationAt(Here) : INDEX_NONE;
	if (Town && Town->AtWarTable(Here))
	{
		OpenWarMap();
		return;
	}
	if (const FName Door = Town && Station == INDEX_NONE ? Town->DoorAt(Here) : FName(); !Door.IsNone())
	{
		StepThrough(Door);
		return;
	}
	if (Station == 3 && Town->GetShrine())
	{
		UAshenGame* Mine = UAshenGame::Get(this);
		if (Mine && Saving < 0.f)
		{
			Mine->Save();
			Town->GetShrine()->Save(GetOwner());
			Saving = UAshenShrine::Lasts - 0.4f;
			ShowCard(TEXT("Saved"), FString::Printf(TEXT("%s, level %d. The crystal keeps your tale"), *Mine->Hero().Name, Mine->Hero().Level));
		}
		return;
	}
	if (AAshenCourt* Yard = Station == INDEX_NONE ? Court() : nullptr)
	{
		if (const int32 Place = Yard->PlaceAt(Here); Place != INDEX_NONE)
		{
			const AAshenCourt::FPlace& At = Yard->Get(Place);
			if (!At.Page.IsNone())
			{
				OpenAt = At.Tab;
				OpenShop = At.Page;
				OpenPage(AshenTradePage);
				return;
			}
			UAshenGame* Mine = UAshenGame::Get(this);
			if (Mine && Mine->ToolRank(At.Kind) < At.Rank)
			{
				static const TCHAR* Needs[] = { TEXT("pick"), TEXT("hatchet"), TEXT("sickle") };
				Say(FString::Printf(TEXT("Needs a better %s: see the forge"), Needs[At.Kind]));
				return;
			}
			CourtPlace = Place;
			Working_ = At.Kind;
			WorkName = At.Say;
			WorkGives = At.Gives;
			WorkRank = At.Rank;
			WorkFor = 0.f;
			WorkTakes = At.Kind == 2 ? 2.f : 3.2f;
			static const TCHAR* Tools[] = { TEXT("tool_pick"), TEXT("tool_hatchet"), TEXT("tool_sickle") };
			TakeTool(Tools[At.Kind]);
			const FVector Toward = At.At - Here;
			GetOwner()->SetActorRotation(FRotator(0.f, Toward.Rotation().Yaw, 0.f));
			return;
		}
	}
	if (Station == INDEX_NONE && Town && !Town->GetFountain()->Near(Here, UAshenFountain::Drinks) && CastLine())
	{
		return;
	}
	if (Station == INDEX_NONE && Town && Town->GetFountain() && Town->GetFountain()->Near(Here, UAshenFountain::Drinks))
	{
		Town->GetFountain()->Drink(GetOwner());
		return;
	}
	if (Station != INDEX_NONE)
	{
		const EAshenPage Pages[] = { EAshenPage::Merchant, EAshenPage::Stash, EAshenPage::Gate, EAshenPage::Heroes, EAshenPage::Kennel };
		OpenPage(static_cast<int32>(Pages[Station]));
	}
}

void UAshenKitComponent::OpenBook(int32 Chapter)
{
	if (AshenCombat::IsAlive(GetOwner()))
	{
		OpenFolio(Chapter);
	}
}

void UAshenKitComponent::EnterDungeon(int32 Floor)
{
	CloseScreen();
	if (Descending >= 0.f)
	{
		return;
	}
	AshenVoice::Play(this, TEXT("gate"));
	// The gate draws them in before the floor below opens.
	DescendTo = FMath::Max(Floor, 1);
	Descending = UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()) ? 1.5f : 0.7f;
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
	if (Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->StartCameraFade(0.f, 1.f, Descending, FLinearColor(0.02f, 0.006f, 0.03f), false, true);
	}
}

void UAshenKitComponent::Shake(float Hard)
{
	Shaking = FMath::Max(Shaking, FMath::Clamp(Hard, 0.f, 1.f));
}

void UAshenKitComponent::EnterRaid(FName InRaid, int32 Tier)
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !FAshenRaidDef::Of(InRaid) || Descending >= 0.f)
	{
		return;
	}
	const int32 Below = Game->RaidFloor(InRaid);
	EnterDungeon(Below);
	RaidTo = InRaid;
	RaidTier = Tier;
}

AAshenRaid* UAshenKitComponent::Raid() const
{
	// Asked every frame, looked for now and then.
	const double Now = GetWorld()->GetTimeSeconds();
	if (!RaidSeen.IsValid() && Now - RaidLooked > 0.5)
	{
		RaidLooked = Now;
		RaidSeen = AAshenRaid::In(this);
	}
	return RaidSeen.Get();
}

float UAshenKitComponent::Pace() const
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !Weapons.IsValidIndex(Weapon))
	{
		return 4.f;
	}
	const FAshenTotals Gear = Game->Totals();
	// The three-blow chain averages a little over a plain blow, and skills add as much again as a quarter.
	return Held().Damage * (1.f + Gear.Damage / 100.f) * (1.f + Gear.Crit / 100.f * (1.f + Gear.CritDamage / 100.f)) * 1.13f * 1.25f / 0.65f;
}

void UAshenKitComponent::StepThrough(FName Shop)
{
	if (Crossing >= 0.f || Descending >= 0.f)
	{
		return;
	}
	CloseScreen();
	SetBlocking(false);
	CrossTo = Shop;
	Crossing = 0.4f;
	AshenVoice::Play(this, TEXT("door"), 0.7f);
	const APawn* Hero = Cast<APawn>(GetOwner());
	if (const APlayerController* Controller = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr; Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->StartCameraFade(0.f, 1.f, Crossing, FLinearColor::Black, false, true);
	}
}

void UAshenKitComponent::Cross()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()));
	if (!Hero || !Town)
	{
		return;
	}
	const float High = Hero->GetSimpleCollisionHalfHeight();
	FTransform At = Town->Arrival(High);
	const FName From = IsValid(Inside) ? Inside->Shop : FName();
	if (IsValid(Inside))
	{
		Inside->Destroy();
	}
	Inside = nullptr;
	if (!CrossTo.IsNone())
	{
		// Rooms stand by themselves, far over the town.
		AAshenShop* Room = GetWorld()->SpawnActor<AAshenShop>(FVector(0.f, 0.f, 45000.f), FRotator::ZeroRotator);
		if (Room && Room->Furnish(CrossTo))
		{
			Inside = Room;
			At = Room->Entry(High);
		}
		else if (Room)
		{
			Room->Destroy();
			At = Town->Doorstep(CrossTo, High);
			Say(TEXT("The door is barred"));
		}
	}
	else if (!From.IsNone())
	{
		At = Town->Doorstep(From, High);
	}
	Town->SetIndoors(Inside != nullptr);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->SetActorLocationAndRotation(At.GetLocation(), At.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	GatherCompany();
	if (Inside)
	{
		ShowCard(Inside->Title, Inside->Keeper + (Inside->Trade.IsEmpty() ? FString() : TEXT(", ") + Inside->Trade.ToLower()));
	}
	if (APlayerController* Controller = Cast<APlayerController>(Hero->GetController()))
	{
		Controller->SetControlRotation(FRotator(-12.f, At.Rotator().Yaw, 0.f));
		if (Controller->PlayerCameraManager)
		{
			Controller->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.9f, FLinearColor::Black);
		}
	}
}

void UAshenKitComponent::GatherCompany()
{
	const AActor* Hero = GetOwner();
	int32 Index = 0;
	for (TActorIterator<AAshenPet> Each(GetWorld()); Each; ++Each, ++Index)
	{
		const FVector Beside = Hero->GetActorRotation().RotateVector(FVector(30.f + 40.f * (Index / 2), Index % 2 ? -170.f : 170.f, 20.f));
		// In the Charnel House the Abomination is the one standing in the circle.
		Each->SetActorHiddenInGame(IsValid(Inside) && Inside->Shop == TEXT("charnel") && Each->Kind == TEXT("abom") && Each->GetLifeSpan() <= 0.f);
		Each->SetActorLocationAndRotation(Hero->GetActorLocation() + Beside, Hero->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UAshenKitComponent::DrinkPotion(bool bMana)
{
	AActor* Hero = GetOwner();
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game || !AshenCombat::IsAlive(Hero))
	{
		return;
	}
	const TCHAR* Current = bMana ? TEXT("CurrentMana") : TEXT("Current HP");
	const double Most = AshenCombat::GetNumber(Hero, bMana ? TEXT("MaxMana") : TEXT("Max HP"), 0.0);
	const double Now = AshenCombat::GetNumber(Hero, Current);
	if (Now >= Most)
	{
		Say(bMana ? TEXT("Your mana is full") : TEXT("Already at full health"));
		return;
	}
	const float Share = Game->DrinkPotion(bMana ? TEXT("mp") : TEXT("hp"));
	if (Share <= 0.f)
	{
		Say(bMana ? TEXT("No mana potions") : TEXT("No health potions"));
		return;
	}
	AshenCombat::SetNumber(Hero, Current, FMath::Min(Now + Most * Share, Most));
	SetHealthBar(Hero);
	AshenVoice::Play(this, TEXT("drink"), 0.7f);

	// The draught works at once; the arm is seen to take it.
	if (HeroBody && HeroBody->IsDressed() && SwingStep == INDEX_NONE && !bBlocking)
	{
		StopDrinking();
		Drinking = 0.f;
		const FLinearColor Draught = bMana ? FLinearColor(0.03f, 0.12f, 0.8f) : FLinearColor(0.7f, 0.02f, 0.02f);
		const FName Free(TEXT("HandGrip_L"));
		Flask.Add(AddPiece(TEXT("Sphere"), Free, FVector(0.f, 0.f, 3.f), FRotator::ZeroRotator, FVector(0.085f, 0.085f, 0.1f), Draught));
		Flask.Add(AddPiece(TEXT("Cylinder"), Free, FVector(0.f, 0.f, 10.f), FRotator::ZeroRotator, FVector(0.03f, 0.03f, 0.06f), Draught * 0.5f));
		Flask.Add(AddPiece(TEXT("Cylinder"), Free, FVector(0.f, 0.f, 14.f), FRotator::ZeroRotator, FVector(0.038f, 0.038f, 0.02f), FLinearColor(0.2f, 0.09f, 0.03f)));
		// What the free hand was carrying is put by for the moment.
		for (UStaticMeshComponent* Piece : ShieldPieces)
		{
			Piece->SetVisibility(false);
		}
	}
}

void UAshenKitComponent::StopDrinking()
{
	if (Drinking < 0.f)
	{
		return;
	}
	Drinking = -1.f;
	for (UStaticMeshComponent* Piece : Flask)
	{
		Piece->DestroyComponent();
	}
	Flask.Reset();
	for (UStaticMeshComponent* Piece : ShieldPieces)
	{
		Piece->SetVisibility(true);
	}
}

void UAshenKitComponent::PoseArms(float DeltaTime)
{
	const AActor* Hero = GetOwner();
	if (!HeroBody || !Hero)
	{
		return;
	}
	const bool bDodging = AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0;
	if (Drinking >= 0.f)
	{
		Drinking += DeltaTime;
		if (Drinking >= AshenMoves::DrinkTime || bDodging)
		{
			StopDrinking();
		}
	}
	if (Flourish >= 0.f)
	{
		Flourish += DeltaTime * 1.3f;
		if (Flourish >= SwingEnds)
		{
			Flourish = -1.f;
		}
	}
	// Only what is swung in one hand is held in the shield's guard; a spear or staff keeps its own.
	const EAshenHold How = bShieldEquipped && Hold == EAshenHold::OneHand ? EAshenHold::SwordShield : Hold;
	EAshenMove Move = EAshenMove::Guard;
	int32 Step = 0;
	float Time = 0.f;
	if (bDodging || bBare || !AshenCombat::IsAlive(Hero))
	{
		Move = EAshenMove::None;
	}
	else if (Working_ >= 0 && Working_ <= 3 && Tool)
	{
		Move = EAshenMove::Work;
		Step = Working_ == 0 ? 1 : Working_ == 1 ? 0 : Working_ == 2 ? 2 : Angling == 1 ? (CastFor_ < 1.f ? 3 : 4) : Angling == 2 ? 5 : 6;
		Time = Working_ == 3 ? (Step == 3 ? CastFor_ : FishFor) : WorkFor;
	}
	else if (Flight.Time >= 0.f && (Flight.Gait == EAshenGait::Leap || Flight.Gait == EAshenGait::Slam))
	{
		// Held up over the head all the way there.
		Move = EAshenMove::Swing;
		Step = 2;
		Time = FMath::Min(Flight.Time / Flight.Takes, 1.f) * 0.2f;
	}
	else if (Spinning > 0.f)
	{
		Move = EAshenMove::Swing;
		Time = 0.31f;
	}
	else if (Drinking >= 0.f)
	{
		Move = EAshenMove::Drink;
		Time = Drinking;
	}
	else if (SwingStep != INDEX_NONE)
	{
		Move = EAshenMove::Swing;
		Step = SwingStep;
		Time = SwingTime;
	}
	else if (Flourish >= 0.f)
	{
		Move = EAshenMove::Swing;
		Step = FlourishStep;
		Time = Flourish;
	}
	else if (bBlocking)
	{
		Move = EAshenMove::Block;
	}
	if (Stowing >= 0.f && Move == EAshenMove::Guard)
	{
		Move = EAshenMove::Stow;
		Step = bOnBack ? 1 : 0;
		Time = Stowing;
	}
	else if (bAway && Move == EAshenMove::Guard)
	{
		// Nothing in hand: the arms swing with the walk.
		Move = EAshenMove::None;
	}
	HeroBody->Perform(How, Move, Step, Time, HoldTilt, SwingStep != INDEX_NONE ? SwingAfter : INDEX_NONE);
	PlaceString();
}

void UAshenKitComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	delete Tread;
	Tread = nullptr;
	CloseScreen();
	if (Hud.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Hud.ToSharedRef());
			if (Corner.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(Corner.ToSharedRef());
			}
		}
		Hud.Reset();
		Corner.Reset();
	}
	if (Card.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Card.ToSharedRef());
		}
		Card.Reset();
	}
	Opening.Reset();
	if (IsValid(Pet))
	{
		Pet->Destroy();
	}
	if (Mapping && KeysAddedTo.IsValid())
	{
		KeysAddedTo->RemoveMappingContext(Mapping);
	}
	Super::EndPlay(EndPlayReason);
}

UStaticMeshComponent* UAshenKitComponent::AddPiece(const TCHAR* Shape, FName Socket, const FVector& Location,
	const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Hero);
	Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	USceneComponent* Held_ = HeroBody && !Socket.IsNone() ? HeroBody->Grip(Socket) : nullptr;
	if (Held_)
	{
		Piece->SetupAttachment(Held_);
	}
	else
	{
		Piece->SetupAttachment(Socket.IsNone() ? Hero->GetRootComponent() : Hero->GetMesh(), Socket);
	}
	Piece->RegisterComponent();
	Piece->SetRelativeLocationAndRotation(Location, Rotation);
	Piece->SetRelativeScale3D(Scale);
	AshenCombat::Tint(Piece, Color);
	return Piece;
}

void UAshenKitComponent::SetWeapon(int32 Index)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero || Weapons.IsEmpty())
	{
		return;
	}
	Weapon = (Index % Weapons.Num() + Weapons.Num()) % Weapons.Num();

	SetBlocking(false);
	SwingStep = INDEX_NONE;
	StopAnimation(0.1f);

	DressArms();
	Say(Held().DisplayName);
}

void UAshenKitComponent::PlayAnimation(const TCHAR* Name, float Rate, int32 Loops)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAnimInstance* Animation = Hero ? Hero->GetMesh()->GetAnimInstance() : nullptr;
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/AshenDescent/Anims/%s.%s"), Name, Name));
	if (Animation && Sequence)
	{
		Playing = Animation->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), 0.08f, 0.12f, Rate, Loops);
	}
}

void UAshenKitComponent::StopAnimation(float BlendOut)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UAnimInstance* Animation = Hero ? Hero->GetMesh()->GetAnimInstance() : nullptr;
	if (Animation && Playing && Animation->Montage_IsPlaying(Playing))
	{
		Animation->Montage_Stop(BlendOut, Playing);
	}
	Playing = nullptr;
}

void UAshenKitComponent::Attack()
{
	const AActor* Hero = GetOwner();
	if (!AshenCombat::IsAlive(Hero) || bBlocking || AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0)
	{
		return;
	}
	if (bAway || (Stowing >= 0.f && bStowTo))
	{
		// Out of the scabbard first, and the blow follows.
		SheathWish = 0;
		Stow(false);
		bStrikeWhenDrawn = true;
		return;
	}
	if (SwingStep == INDEX_NONE)
	{
		StartSwing(0);
	}
	else
	{
		bNextQueued = true;
	}
}

void UAshenKitComponent::StartSwing(int32 Step)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	Lesson(1);
	SwingAfter = SwingStep;
	SwingStep = Step;
	SwingTime = 0.f;
	bStruck = false;
	bNextQueued = false;
	// Swings go where the camera looks.
	Hero->SetActorRotation(FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f));
	StopDrinking();
	if (Held().ShotSpeed <= 0.f)
	{
		// A dagger is quick through the air, a blade cuts it, and a great axe has to be heaved.
		const FString Arm = WeaponNames[Weapon].ToString();
		const bool bLight = Hold == EAshenHold::Daggers || Arm.Contains(TEXT("Dagger")) || Arm.Contains(TEXT("Fist")) || Arm.Contains(TEXT("Wand"));
		const bool bHeavy = Hold == EAshenHold::TwoAxe || Hold == EAshenHold::TwoSword || Hold == EAshenHold::Scythe || Arm.Contains(TEXT("Hammer")) || Arm.Contains(TEXT("Mace")) || Arm.Contains(TEXT("Staff"));
		AshenVoice::Play(this, bLight ? TEXT("swing_light") : bHeavy ? TEXT("swing_heavy") : TEXT("swing_blade"), 0.6f);
		if (Step == 2 || FMath::FRand() < 0.16f)
		{
			AshenVoice::Play(this, TEXT("v_hero"), 0.45f);
		}
	}
	Flourish = -1.f;
	if ((!HeroBody || !HeroBody->IsDressed()) && Held().SwingAnimations.IsValidIndex(Step))
	{
		PlayAnimation(*Held().SwingAnimations[Step], Held().Speed, 1);
	}
}

void UAshenKitComponent::StrikeNow()
{
	AActor* Hero = GetOwner();
	const FAshenWeaponRow& Stats = Held();
	Combo = ComboLeft > 0.f ? Combo % 3 + 1 : 1;
	ComboLeft = 4.f;
	const float Chain = Combo == 3 ? 1.3f : Combo == 2 ? 1.1f : 1.f;
	FillGauge(Combo == 3 ? 22.f : 8.f);
	if (Stats.ShotSpeed > 0.f)
	{
		CastShot();
		return;
	}
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), Stats.Reach))
	{
		const FVector Struck = AshenCombat::Nearest(Enemy, Hero->GetActorLocation() + Hero->GetActorForwardVector() * 40.f + FVector(0.f, 0.f, 20.f));
		const FVector Toward = (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
		if (AshenCombat::Before(Hero, Enemy, Stats.Arc))
		{
			const float Hit = WithGear(Stats.Damage) * Chain;
			AshenCombat::Damage(Enemy, Hit, Hero);
			Heal(Hit * Buff(TEXT("lust")) / 100.f);
			Landed(Enemy, Hit);
			// The sparks fly where the blade met the body.
			AAshenSparks::Play(GetWorld(), Struck, EAshenSpell::HitSpark);
			if (AshenCombat::IsAlive(Enemy))
			{
				// The third blow of the chain has the whole body behind it.
				AshenCombat::Shove(Enemy, Toward, Stats.Knockback * (Combo == 3 ? 1.5f : 0.8f));
			}
		}
	}
}

FAshenLook UAshenKitComponent::CastLook() const
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game)
	{
		return FAshenLook();
	}
	const FAshenItem* Item = Game->Hero().Worn.FindByPredicate([](const FAshenItem& Worn) { return Worn.Slot == TEXT("Weapon"); });
	const FString Name = Item ? Item->Name : FString();
	auto Has = [&Name](std::initializer_list<const TCHAR*> Words)
	{
		for (const TCHAR* Word : Words)
		{
			if (Name.Contains(Word))
			{
				return true;
			}
		}
		return false;
	};
	const FName HeroClass = Game->Hero().HeroClass;
	FName Element = HeroClass == TEXT("Necromancer") ? TEXT("Death") : HeroClass == TEXT("Shaman") ? TEXT("Nature")
		: HeroClass == TEXT("Paladin") ? TEXT("Holy") : TEXT("Arcane");
	if (Has({ TEXT("Cinder"), TEXT("Ember"), TEXT("Flame"), TEXT("Sun") })) Element = TEXT("Fire");
	else if (Has({ TEXT("Frost"), TEXT("Winter"), TEXT("Rime") })) Element = TEXT("Ice");
	else if (Has({ TEXT("Storm"), TEXT("Thunder"), TEXT("Spark") })) Element = TEXT("Lightning");
	return FAshenLook::Of(Element);
}

void UAshenKitComponent::CastShot()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero)
	{
		return;
	}
	const FAshenWeaponRow& Stats = Held();
	const FAshenLook Look = CastLook();
	AshenVoice::Play(this, WeaponNames[Weapon] == TEXT("Bow") || WeaponNames[Weapon] == TEXT("Crossbow") ? FString(TEXT("bow")) : TEXT("cast_") + Look.Element.ToString(), 0.55f);
	const FVector From = Hero->GetActorLocation() + FVector(0.f, 0.f, 25.f) + Hero->GetActorForwardVector() * 70.f;
	FRotator Aim(0.f, Hero->GetActorRotation().Yaw, 0.f);
	float Best = FMath::Cos(FMath::DegreesToRadians(Stats.Arc));
	for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), Stats.Reach))
	{
		const FVector Toward = (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
		const float Straightness = FVector::DotProduct(Hero->GetActorForwardVector(), Toward);
		if (Straightness > Best)
		{
			Best = Straightness;
			Aim = (Enemy->GetActorLocation() - From).Rotation();
		}
	}

	const FTransform At(Aim, From);
	if (AAshenBolt* Bolt = GetWorld()->SpawnActorDeferred<AAshenBolt>(AAshenBolt::StaticClass(), At, Hero, Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Bolt->bCast = true;
		Bolt->Look = Look;
		const float Hit = WithGear(Stats.Damage) * (Combo == 3 ? 1.3f : Combo == 2 ? 1.1f : 1.f);
		Bolt->Damage = Hit;
		Bolt->bArrow = WeaponNames[Weapon] == TEXT("Bow") || WeaponNames[Weapon] == TEXT("Crossbow");
		Bolt->OnHit = [Kit = TWeakObjectPtr<UAshenKitComponent>(this), Hit](ACharacter* Enemy)
		{
			if (Kit.IsValid())
			{
				AshenCombat::Damage(Enemy, Hit, Kit->GetOwner());
				Kit->Heal(Hit * Kit->Buff(TEXT("lust")) / 100.f);
				Kit->Landed(Enemy, Hit);
			}
		};
		Bolt->Speed = Stats.ShotSpeed;
		Bolt->Range = Stats.Reach;
		Bolt->Knockback = Stats.Knockback;
		Bolt->FinishSpawning(At);
	}

	if (WeaponNames[Weapon] == TEXT("Bow") || WeaponNames[Weapon] == TEXT("Crossbow"))
	{
		return;
	}
	// The flash is at the head of the staff or wand.
	FVector Tip = From;
	if (WeaponPieces.Num() && WeaponPieces[0] && WeaponPieces[0]->GetStaticMesh())
	{
		const float Top = WeaponPieces[0]->GetStaticMesh()->GetBoundingBox().Max.Z;
		Tip = WeaponPieces[0]->GetComponentTransform().TransformPosition(FVector(0.f, 0.f, Top));
	}
	AAshenSparks::Play(GetWorld(), Tip, EAshenSpell::CastFlash, 0.f, 0.f, nullptr, &Look);
}

void UAshenKitComponent::SetBlocking(bool bNewBlocking)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero || bNewBlocking == bBlocking || (bNewBlocking && !AshenCombat::IsAlive(Hero)))
	{
		return;
	}
	bBlocking = bNewBlocking;
	UpdateSpeed();
	if (bBlocking)
	{
		DrawNow();
		SwingStep = INDEX_NONE;
		StopAnimation(0.05f);
		StopDrinking();
		if (!HeroBody || !HeroBody->IsDressed())
		{
			PlayAnimation(bShieldEquipped ? TEXT("A_BlockShield") : *Held().BlockAnimation, 1.f, 1000);
		}
	}
	else
	{
		StopAnimation(0.1f);
	}
}

void UAshenKitComponent::UpdateSpeed()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero || WalkSpeed <= 0.f)
	{
		return;
	}
	float Speed = WalkSpeed * (1.f + (GearSpeed + Buff(TEXT("spd"))) / 100.f) * (bBlocking ? 0.4f : 1.f) * (Dragged > 0.f ? 0.35f : 1.f) * (CastPlace != INDEX_NONE ? 0.45f : 1.f);
	// Below a quarter of health: slow, and slower still while the weight is on the bad leg.
	const double HP = AshenCombat::GetNumber(Hero, TEXT("Current HP"), 1.0);
	const double MaxHP = FMath::Max(AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0), 1.0);
	if (HP < MaxHP * 0.25)
	{
		Speed *= 0.5f - 0.18f * (HeroBody ? HeroBody->BadStep() : 0.f);
	}
	Hero->GetCharacterMovement()->MaxWalkSpeed = Speed;
}

float UAshenKitComponent::Weight() const
{
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Game)
	{
		return 90.f;
	}
	float Sum = Game->Hero().Person.Female ? 66.f : 78.f;
	for (const FAshenItem& Item : Game->Hero().Worn)
	{
		if (Item.Slot == TEXT("Armor"))
		{
			auto Has = [&Item](std::initializer_list<const TCHAR*> Words)
			{
				for (const TCHAR* Word : Words)
				{
					if (Item.Base.Contains(Word) || Item.Name.Contains(Word))
					{
						return true;
					}
				}
				return false;
			};
			Sum += Has({ TEXT("Plate"), TEXT("Mail"), TEXT("Aegis"), TEXT("Bulwark"), TEXT("Brigandine"), TEXT("Cuirass"), TEXT("Hauberk") }) ? 28.f
				: Has({ TEXT("Leather"), TEXT("Jerkin"), TEXT("Vest"), TEXT("Coat"), TEXT("Hide"), TEXT("Scale"), TEXT("Surcoat") }) ? 11.f : 4.f;
		}
	}
	Sum += bShieldEquipped ? 8.f : 0.f;
	// How well they stand their ground is worth as much as what they weigh.
	const FName Calling = Game->Hero().HeroClass;
	Sum *= Calling == TEXT("Warrior") ? 1.15f : Calling == TEXT("Paladin") ? 1.25f : Calling == TEXT("Mage") || Calling == TEXT("Necromancer") ? 0.82f : Calling == TEXT("Rogue") ? 0.9f : 1.f;
	return Sum * (bBlocking ? bShieldEquipped ? 1.7f : 1.25f : 1.f);
}

void UAshenKitComponent::Jolt(const FVector& Speed)
{
	const float Fast = Speed.Size2D();
	// A second knock on the heels of the first adds little.
	Shoved = FVector(Speed.X, Speed.Y, 0.0) * (SinceJolt < 0.5f ? 0.35f : 1.f) + Shoved * 0.3f;
	SinceJolt = 0.f;
	Shaking = FMath::Max(Shaking, FMath::Clamp(Fast / 420.f, 0.f, 1.f));
	if (HeroBody)
	{
		HeroBody->Knock(Speed, Fast / 420.f);
	}
	if (bBlocking && Fast > 60.f)
	{
		// Boots scrape as the guard is driven back.
		AAshenSparks::Play(GetWorld(), GetOwner()->GetActorLocation() - FVector(0.f, 0.f, 80.f), EAshenSpell::HitSpark);
	}
}

float UAshenKitComponent::FilterDamage(float Damage, AActor* Causer)
{
	AActor* Hero = GetOwner();
	if (Damage <= 0.f || !Hero)
	{
		return Damage;
	}
	if (UAshenMonsterComponent* Attacker = Causer ? Causer->FindComponentByClass<UAshenMonsterComponent>() : nullptr)
	{
		Attacker->Strike();
		AshenCombat::ShoveFrom(Causer, Hero, FMath::Sqrt(Damage));
		Damage *= Attacker->DamageScale * (Attacker->Weak > 0.f ? 0.75f : 1.f) * Attacker->Bites(HeroLevel());
		if (Attacker->Has(TEXT("Vampiric")) && AshenCombat::IsAlive(Causer))
		{
			const double Most = AshenCombat::GetNumber(Causer, TEXT("Max HP"), 1.0);
			AshenCombat::SetNumber(Causer, TEXT("Current HP"), FMath::Min(AshenCombat::GetNumber(Causer, TEXT("Current HP")) + Most * 0.05, Most));
		}
	}
	if (Risen > GetWorld()->GetTimeSeconds())
	{
		// Just back from the dead: nothing takes hold for a moment.
		return 0.f;
	}
	if (const AAshenFloor* Below = Floor(); Below && Below->FloorNumber <= 3 && HeroLevel() < 6)
	{
		// The first floors are kinder to the new, and less so with every level.
		Damage *= 1.f - 0.45f * (6 - HeroLevel()) / 5.f;
	}
	bool bRang = false;
	if (bBlocking && Causer)
	{
		const FVector Toward = (Causer->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(Hero->GetActorForwardVector(), Toward) > 0.2f)
		{
			const bool bWithShield = bShieldEquipped;
			Damage *= 1.f - (bWithShield ? HeroStats.ShieldBlockedShare : Held().BlockedShare);
			Say(TEXT("Blocked"));
			FAshenMeter::Of().Word(Hero->GetActorLocation() + FVector(0.f, 0.f, 100.f), TEXT("Blocked"), FLinearColor(0.75f, 0.85f, 1.f), GetWorld()->GetTimeSeconds());
			AshenVoice::Play(this, TEXT("block"), 0.8f);
			bRang = true;
			AAshenSparks::Play(GetWorld(), Hero->GetActorLocation() + Hero->GetActorForwardVector() * 60.f, EAshenSpell::BlockClang);
		}
	}
	if (UAshenGame* Game = UAshenGame::Get(this))
	{
		Damage *= 1.f - FMath::Min(Game->Totals().Armor + Buff(TEXT("arm")), 75.f) / 100.f;
		Damage *= 1.f - (GuardLeft > 0.f ? GuardCut : 0.f);
	}
	if (Shield > 0.f)
	{
		const float Soaked = FMath::Min(Shield, Damage);
		Shield -= Soaked;
		if (IsValid(Barrier))
		{
			Barrier->Hit();
		}
		Damage -= Soaked;
	}
	if (UAshenGame* Game = UAshenGame::Get(this); Game && Damage > 0.f)
	{
		if (!bRang)
		{
			AshenVoice::Play(this, TEXT("hurt"), 0.8f);
			if (FMath::FRand() < 0.5f)
			{
				AshenVoice::Play(this, TEXT("v_hero"), 0.6f);
			}
		}
		if (FMath::FRand() < 0.35f)
		{
			Game->Wear(false);
		}
		// A Phoenix Feather burns up in the place of the one who carries it.
		int32* Feathers = Game->Hero().Potions.Find(TEXT("fe"));
		if (Feathers && *Feathers > 0 && Damage >= AshenCombat::GetNumber(Hero, TEXT("Current HP")))
		{
			--*Feathers;
			Game->Save();
			AshenCombat::SetNumber(Hero, TEXT("Current HP"), AshenCombat::GetNumber(Hero, TEXT("Max HP")) * 0.5);
			const FAshenLook Fire = FAshenLook::Of(TEXT("Fire"));
			AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Nova, 420.f, 0.f, nullptr, &Fire);
			Tell(TEXT("The Phoenix Feather burns up, and you do not."), 5.f);
			return 0.f;
		}
		if (Damage >= AshenCombat::GetNumber(Hero, TEXT("Current HP")) && Game->BurnEmber())
		{
			Rise();
			return 0.f;
		}
	}
	FAshenMeter::Of().Hurt(Hero->GetActorLocation() + FVector(0.f, 0.f, 70.f), Damage, GetWorld()->GetTimeSeconds());
	if (const UAshenMonsterComponent* Who = Causer ? Causer->FindComponentByClass<UAshenMonsterComponent>() : nullptr; Who && Who->Kin && Damage > 0.f && !bRang && FMath::FRand() < 0.4f)
	{
		Who->Kin->Touch(*this, Damage, Causer);
	}
	return Damage;
}

void UAshenKitComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero)
	{
		return;
	}
	if (!bReady)
	{
		BindInput();
		return;
	}
	if (!AshenCombat::IsAlive(Hero))
	{
		SetBlocking(false);
		UAshenGame* Game = UAshenGame::Get(this);
		if (!bDied && Game)
		{
			bDied = true;
			// Falling in a raid costs the attempt, and nothing else.
			const int32 Lost = Raid() ? 0 : Game->PayForDeath();
			if (Lost > 0)
			{
				Say(FString::Printf(TEXT("You lost %d Cinders"), Lost));
			}
		}
		return;
	}
	UpdateSpeed();
	FlightTick(DeltaTime);
	SinceJolt += DeltaTime;
	if (!bUnlaunched)
	{
		bUnlaunched = true;
		AshenCombat::SetNumber(Hero, TEXT("Melee Knockback Impulse"), 0.0);
		AshenCombat::SetNumber(Hero, TEXT("Melee Launch Impulse"), 0.0);
	}
	if (!Shoved.IsNearlyZero(8.0))
	{
		FHitResult Wall;
		Hero->AddActorWorldOffset(Shoved * DeltaTime, true, &Wall);
		Shoved = Wall.bBlockingHit ? FVector::ZeroVector : Shoved * FMath::Exp(-6.f * DeltaTime);
	}
	if (bBlocking)
	{
		// The guard faces where the camera looks.
		Hero->SetActorRotation(FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f));
	}

	if (AshenUi::Choices().bAuto && !bBlocking && SwingStep == INDEX_NONE && !Screen.IsValid())
	{
		// By itself, at whoever is within reach ahead.
		for (ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), Held().Reach * 0.95f))
		{
			const FVector Toward = (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
			if (FVector::DotProduct(FRotator(0.0, Hero->GetControlRotation().Yaw, 0.0).Vector(), Toward) > 0.5)
			{
				Attack();
				break;
			}
		}
	}

	for (TPair<FName, float>& Cooldown : Waiting)
	{
		Cooldown.Value = FMath::Max(0.f, Cooldown.Value - DeltaTime);
	}
	for (auto It = Buffs.CreateIterator(); It; ++It)
	{
		It->Value.Y -= DeltaTime;
		if (It->Value.Y <= 0.f)
		{
			It.RemoveCurrent();
		}
	}
	GuardLeft -= DeltaTime;
	if (Buffs.Num() + (RegenLeft > 0.f ? 1 : 0) > 0 && !IsValid(BlessedBy))
	{
		BlessedBy = AAshenSigil::Crown(Hero);
	}
	if (IsValid(BlessedBy))
	{
		BlessedBy->Blessings.Reset();
		Buffs.GetKeys(BlessedBy->Blessings);
		if (RegenLeft > 0.f)
		{
			BlessedBy->Blessings.Add(TEXT("reg"));
		}
	}
	if (RegenLeft > 0.f)
	{
		RegenLeft -= DeltaTime;
		Heal(RegenPerSecond * DeltaTime);
	}
	if (Buff(TEXT("mpr")) > 0.f)
	{
		ManaRegenOwed += Buff(TEXT("mpr")) * 0.1f * DeltaTime;
		if (ManaRegenOwed >= 1.f)
		{
			AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), FMath::Min(AshenCombat::GetNumber(Hero, TEXT("CurrentMana")) + ManaRegenOwed,
				AshenCombat::GetNumber(Hero, TEXT("MaxMana"))));
			ManaRegenOwed = 0.f;
		}
	}
	for (int32 Index = Later.Num() - 1; Index >= 0; --Index)
	{
		Later[Index].In -= DeltaTime;
		if (Later[Index].In <= 0.f)
		{
			const TFunction<void()> Do = Later[Index].Do;
			Later.RemoveAt(Index);
			Do();
		}
	}
	// A new level mends some wounds and fills the mana, as in the web game.
	if (UAshenGame* Game = UAshenGame::Get(this))
	{
		const int32 Level = Game->Hero().Level;
		if (SeenLevel > 0 && Level > SeenLevel)
		{
			RefreshHero(false);
			Heal(AshenCombat::GetNumber(Hero, TEXT("Max HP")) * 0.4f);
			AshenCombat::SetNumber(Hero, TEXT("CurrentMana"), AshenCombat::GetNumber(Hero, TEXT("MaxMana")));
			AAshenSparks::Play(GetWorld(), Hero->GetActorLocation(), EAshenSpell::Heal, 120.f, 1.f, Hero);
			AshenVoice::Play(this, TEXT("level"));
			Say(FString::Printf(TEXT("Level %d!"), Level));
			ShowCard(FString::Printf(TEXT("Level %d"), Level), TEXT("a skill point to spend: press K"));
		}
		SeenLevel = Level;
	}

	{
		const bool bRolls = AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0;
		if (bRolls && !bWasRolling)
		{
			AshenVoice::Play(this, TEXT("dodge"), 0.7f);
			Lesson(2);
		}
		bWasRolling = bRolls;
		const AAshenFloor* Below = Floor();
		const AAshenRaid* Field = Raid();
		const TCHAR* Air = TEXT("inside");
		if (Field)
		{
			const FString Which = Field->GetKey().ToString();
			Air = Which == TEXT("skarn") ? TEXT("dune") : Which == TEXT("ash") ? TEXT("ember") : Which == TEXT("vhool") ? TEXT("mire") : TEXT("snow");
		}
		else if (Below)
		{
			if (const FAshenWild* Wild = FAshenWild::Of(Below->FloorNumber))
			{
				using ELie = FAshenWild::ELie;
				Air = Wild->Lie == ELie::Moor ? TEXT("wood") : Wild->Lie == ELie::Dunes ? TEXT("dune") : Wild->Lie == ELie::Snow ? TEXT("snow") : TEXT("mire");
			}
			else
			{
				const FAshenZone& Zone = FAshenZone::Of(Below->FloorNumber);
				Air = Zone.IsForest() ? TEXT("wood") : Zone.Weather == FAshenZone::EWeather::Snow ? TEXT("snow") : Zone.Weather == FAshenZone::EWeather::Embers ? TEXT("ember") : Zone.Weather == FAshenZone::EWeather::Drips ? TEXT("cave") : TEXT("crypt");
			}
		}
		else if (!IsValid(Inside))
		{
			static const TCHAR* Towns[] = { TEXT("town"), TEXT("snow"), TEXT("ember"), TEXT("mire"), TEXT("shore"), TEXT("star") };
			Air = Towns[FMath::Clamp(AAshenTown::Standing(), 0, 5)];
		}
		AshenVoice::Air(this, Air);
		if (!Tread)
		{
			Tread = new FAshenTread();
		}
		if (!bRolls && HeroBody && !IsValid(Stage))
		{
			Tread->Walk(Hero, HeroBody->Wearing(), DeltaTime);
		}
		AshenVoice::Music(this, Field ? (Field->IsFighting() ? TEXT("boss") : TEXT("dungeon")) : !Below ? TEXT("camp") : AshenCombat::IsAlive(Below->GetBoss()) ? TEXT("boss") : TEXT("dungeon"));
	}
	GuideTick(DeltaTime);
	MindSheath(DeltaTime);
	TakeSupplies(DeltaTime);
	GatherTick(DeltaTime);
	WorkTick(DeltaTime);
	Dragged = FMath::Max(0.f, Dragged - DeltaTime);
	if (const ACharacter* Walker = Cast<ACharacter>(GetOwner()))
	{
		const FVector Is = Walker->GetActorLocation();
		const UCharacterMovementComponent* Legs = Walker->GetCharacterMovement();
		if (Legs->IsMovingOnGround() && (Trail.IsEmpty() || FVector::Dist(Trail.Last(), Is) > 160.0))
		{
			// A leap to another place starts it again.
			if (Trail.Num() && FVector::Dist(Trail.Last(), Is) > 1500.0)
			{
				Trail.Reset();
			}
			Trail.Add(Is);
			if (Trail.Num() > 60)
			{
				Trail.RemoveAt(0);
			}
		}
		const bool bPushing = Legs->GetCurrentAcceleration().Size2D() > 1.0;
		if (FVector::Dist2D(Is, PushedAt) > 45.0 || (!bPushing && PushFor < 2.2f))
		{
			PushedAt = Is;
			PushFor = 0.f;
		}
		else if (bPushing)
		{
			PushFor += DeltaTime;
		}
	}
	if (CastPlace != INDEX_NONE)
	{
		const ACharacter* Caster = Cast<ACharacter>(GetOwner());
		if (!AshenCombat::IsAlive(Caster) || AshenCombat::GetNumber(Caster, TEXT("DodgeTimeLeft")) > 0.0 || bBlocking || Caster->GetCharacterMovement()->IsFalling())
		{
			BreakCast(TEXT("The spell breaks off"));
		}
		else if ((CastFor -= DeltaTime) <= 0.f)
		{
			const int32 Which = CastPlace;
			CastPlace = INDEX_NONE;
			Loose(Which);
		}
	}
	if (Ails.Num())
	{
		UntilSting -= DeltaTime;
		const bool bNow = UntilSting <= 0.f;
		UntilSting = bNow ? 0.6f : UntilSting;
		float Sum = 0.f;
		for (auto It = Ails.CreateIterator(); It; ++It)
		{
			Sum += It->Value.X * 0.6f;
			It->Value.Y -= DeltaTime;
			if (It->Value.Y <= 0.f)
			{
				It.RemoveCurrent();
			}
		}
		if (bNow)
		{
			Sting(Sum);
		}
	}
	ComboLeft -= DeltaTime;
	Combo = ComboLeft > 0.f ? Combo : 0;
	Empowered -= DeltaTime;
	FoeFor -= DeltaTime;
	{
		// A blow taken fills the gauge a little; peace lets it drain.
		const double HP = AshenCombat::GetNumber(Hero, TEXT("Current HP"));
		if (HP < GaugeHP - 0.05)
		{
			FillGauge(4.f);
		}
		GaugeHP = HP;
		if (Quiet > 8.f && Gauge < 100.f)
		{
			Gauge = FMath::Max(0.f, Gauge - 6.f * DeltaTime);
		}
		for (FVector2f& Each : Dealt)
		{
			Each.X += DeltaTime;
		}
		Dealt.RemoveAll([](const FVector2f& Each) { return Each.X > 8.f; });
		FightFor = Dealt.Num() ? FightFor + DeltaTime : 0.f;
	}

	ShieldTime -= DeltaTime;
	if (ShieldTime <= 0.f)
	{
		Shield = 0.f;
	}
	if (Shield <= 0.f && IsValid(Barrier))
	{
		Barrier->Stop();
		Barrier = nullptr;
	}

	if (SwingStep != INDEX_NONE)
	{
		if (AshenCombat::GetNumber(Hero, TEXT("DodgeTimeLeft")) > 0.0)
		{
			// Dodging cancels the swing.
			SwingStep = INDEX_NONE;
			StopAnimation(0.05f);
		}
		else
		{
			const FAshenWeaponRow& Stats = Held();
			SwingTime += DeltaTime * Stats.Speed;
			if (!bStruck && SwingTime >= StrikeAt)
			{
				bStruck = true;
				StrikeNow();
			}
			// A combo ends after its last swing; casting goes on as long as it is asked for.
			if (bNextQueued && SwingTime >= ChainAt && Stats.SwingAnimations.Num() > 0
				&& (SwingStep + 1 < Stats.SwingAnimations.Num() || Stats.ShotSpeed > 0.f))
			{
				StartSwing((SwingStep + 1) % Stats.SwingAnimations.Num());
			}
			else if (SwingTime >= SwingEnds)
			{
				SwingStep = INDEX_NONE;
			}
		}
	}

	EaseCamera(DeltaTime);
	{
		// At peace the camera goes round the hero, who walks whichever way they are sent; in a fight they face where it looks.
		const bool bFights = !bAway || Stowing >= 0.f || SwingStep != INDEX_NONE || bBlocking || Flourish >= 0.f;
		Hero->bUseControllerRotationYaw = bFights;
		Hero->GetCharacterMovement()->bOrientRotationToMovement = !bFights;
		Hero->GetCharacterMovement()->RotationRate = FRotator(0.f, 620.f, 0.f);
	}
	if (const AAshenTown* Town = Opening.IsValid() ? nullptr : Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass())))
	{
		// Whoever slips through the ground is set back on their feet.
		ACharacter* Fallen = Cast<ACharacter>(GetOwner());
		if (Fallen && Fallen->GetActorLocation().Z < (IsValid(Inside) ? Inside->GetActorLocation().Z : 0.0) - 700.0)
		{
			const float High = Fallen->GetSimpleCollisionHalfHeight();
			const FTransform Safe = IsValid(Inside) ? Inside->Entry(High) : Town->Arrival(High);
			Fallen->GetCharacterMovement()->StopMovementImmediately();
			Fallen->SetActorLocation(Safe.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
			GatherCompany();
		}
	}
	if (Crossing >= 0.f)
	{
		Crossing -= DeltaTime;
		if (Crossing < 0.f)
		{
			Cross();
		}
	}
	else if (IsValid(Inside) && Inside->PastDoor(GetOwner()->GetActorLocation()))
	{
		StepThrough(NAME_None);
	}
	if (Saving >= 0.f)
	{
		// The heroes' page follows, unless the hero has walked off by then.
		Saving -= DeltaTime;
		const AAshenTown* Near = Saving < 0.f ? Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass())) : nullptr;
		if (Near && !IsValid(Inside) && Descending < 0.f && !Screen.IsValid() && Near->StationAt(GetOwner()->GetActorLocation()) == 3)
		{
			OpenPage(static_cast<int32>(EAshenPage::Heroes));
		}
	}
	if (Descending >= 0.f)
	{
		Descending -= DeltaTime;
		if (const AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass())))
		{
			Cast<APawn>(GetOwner())->AddMovementInput((Town->GetStationLocation(2) + FVector(700.f, 0.f, 0.f) - GetOwner()->GetActorLocation()).GetSafeNormal2D());
		}
		if (Descending < 0.f && !RaidTo.IsNone())
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenFloor"), true, FString::Printf(TEXT("Raid=%s?Full=%d?Floor=%d"), *RaidTo.ToString(), RaidTier, DescendTo));
			return;
		}
		if (Descending < 0.f)
		{
			UGameplayStatics::OpenLevel(this, TEXT("/Game/AshenDescent/Maps/Lvl_AshenFloor"), true, FString::Printf(TEXT("Floor=%d"), DescendTo));
			return;
		}
	}
	if (Card.IsValid() && Card->IsOver())
	{
		if (UGameViewportClient* View = GetWorld()->GetGameViewport())
		{
			View->RemoveViewportWidgetContent(Card.ToSharedRef());
		}
		Card.Reset();
	}
	PoseArms(DeltaTime);
	StandClear(DeltaTime);
	UpdateHud(DeltaTime);
}

void UAshenKitComponent::StandClear(float DeltaTime)
{
	// Nobody walks through the flank of a great beast: they are pressed out of it, and slide along it.
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!AshenCombat::IsAlive(Hero) || IsValid(Inside))
	{
		return;
	}
	for (const ACharacter* Other : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 60.f))
	{
		const AshenCombat::FHull Is = AshenCombat::HullOf(Other);
		if (FMath::Max(Is.Half.X, Is.Half.Y) < 62.0)
		{
			continue;
		}
		const FVector Own = Is.Space.InverseTransformPosition(Hero->GetActorLocation()) - Is.Middle;
		const FVector2D Room(Is.Half.X * 0.72 + 20.0, Is.Half.Y * 0.72 + 20.0);
		const FVector2D In(Room.X - FMath::Abs(Own.X), Room.Y - FMath::Abs(Own.Y));
		if (In.X <= 0.0 || In.Y <= 0.0 || FMath::Abs(Own.Z) > Is.Half.Z + 60.0)
		{
			continue;
		}
		const FVector Way = In.X < In.Y ? FVector(Own.X < 0.0 ? -1.0 : 1.0, 0.0, 0.0) : FVector(0.0, Own.Y < 0.0 ? -1.0 : 1.0, 0.0);
		Hero->AddActorWorldOffset(Is.Space.TransformVectorNoScale(Way) * FMath::Min(FMath::Min(In.X, In.Y), 620.0 * DeltaTime), true);
	}
}

void UAshenKitComponent::UpdateHud(float DeltaTime)
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	UAshenGame* Game = UAshenGame::Get(this);
	if (!Hero || !Viewport || !Game)
	{
		return;
	}
	if (!Hud.IsValid())
	{
		Hud = SNew(SAshenHud);
		if (Opening.IsValid())
		{
			Hud->SetVisibility(EVisibility::Collapsed);
		}
		Viewport->AddViewportWidgetContent(Hud.ToSharedRef(), 5);
		Corner = SNew(SAshenCorner)
			.Visibility_Lambda([Over = TWeakPtr<SAshenHud>(Hud)] { const TSharedPtr<SAshenHud> Is = Over.Pin(); return Is.IsValid() && Is->GetVisibility().IsVisible() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			.OnFolio(FSimpleDelegate::CreateWeakLambda(this, [this] { KeepPointer(); OpenFolio(0); }))
			.OnSettings(FSimpleDelegate::CreateWeakLambda(this, [this] { KeepPointer(); OpenOptions(0); }));
		Viewport->AddViewportWidgetContent(Corner.ToSharedRef(), 6);
		// The template's bar over the hero's head gives way to the ones along the bottom.
		TInlineComponentArray<USceneComponent*> Pieces(Hero);
		for (USceneComponent* Piece : Pieces)
		{
			if (Piece->GetClass()->GetName() == TEXT("WidgetComponent"))
			{
				Piece->SetVisibility(false);
			}
		}
	}

	const AAshenTown* Town = Cast<AAshenTown>(UGameplayStatics::GetActorOfClass(this, AAshenTown::StaticClass()));
	const int32 Station = Town ? Town->StationAt(Hero->GetActorLocation()) : INDEX_NONE;
	FAshenHudState State;
	State.Hero = Game->Hero().Name;
	State.Gold = Game->Hero().Gold;
	State.Weapon = Held().DisplayName + (bShieldEquipped ? TEXT(" and shield") : TEXT(""));
	State.HealthPotions = Game->PotionCount(TEXT("hp"));
	State.ManaPotions = Game->PotionCount(TEXT("mp"));
	State.Health = FMath::Max(AshenCombat::GetNumber(Hero, TEXT("Current HP")), 0.0);
	State.MaxHealth = AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0);
	State.Mana = AshenCombat::GetNumber(Hero, TEXT("CurrentMana"));
	State.MaxMana = AshenCombat::GetNumber(Hero, TEXT("MaxMana"), 1.0);
	State.Shield = Shield;
	for (const FName& Id : Game->Hero().Bar)
	{
		if (const FAshenTreeRow* Skill = Game->SkillTree().Find(Id))
		{
			State.Skills.Add({ Id, Skill->DisplayName, FMath::RoundToInt(Skill->Mana), Waiting.FindRef(Id), Skill->Cooldown });
		}
		else
		{
			// A key with nothing on it.
			State.Skills.AddDefaulted();
		}
	}
	State.HeroClass = Game->Hero().HeroClass;
	MarkAim();
	State.Level = Game->Hero().Level;
	State.Experience = static_cast<float>(Game->Hero().Experience) / FMath::Max(UAshenGame::ExperienceFor(State.Level), 1);
	State.SkillPoints = Game->Hero().SkillPoints;
	State.Prompt = Town && Town->AtWarTable(Hero->GetActorLocation()) ? FString(TEXT("Study the War Table")) : Station != INDEX_NONE ? AAshenTown::StationName(Station) : FString();
	if (Town && State.Prompt.IsEmpty() && Town->GetFountain() && Town->GetFountain()->Near(Hero->GetActorLocation(), UAshenFountain::Drinks))
	{
		State.Prompt = TEXT("Drink from the Healing Fountain");
	}
	if (Crossing >= 0.f)
	{
		State.Prompt.Reset();
	}
	else if (IsValid(Inside))
	{
		State.Prompt = Inside->BenchAt(Hero->GetActorLocation()) ? Inside->BenchAt(Hero->GetActorLocation())->Say : Inside->AtCounter(Hero->GetActorLocation()) ? (Inside->Business == 1 ? TEXT("Trade with ") : Inside->Business == 2 ? TEXT("Your stash: ") : Inside->Business == 5 ? TEXT("Companions: ") : TEXT("Talk to ")) + Inside->Keeper
			: Inside->AtDoor(Hero->GetActorLocation()) ? FString(TEXT("Leave")) : FString();
	}
	else if (const FName Door = Town && Station == INDEX_NONE ? Town->DoorAt(Hero->GetActorLocation()) : FName(); !Door.IsNone())
	{
		for (const AAshenShop::FDoor& Each : AAshenShop::Doors())
		{
			if (Each.Id == Door)
			{
				State.Prompt = TEXT("Enter ") + Each.Title;
			}
		}
	}
	else if (const AAshenRaid* Field = Raid())
	{
		State.Prompt = Field->Prompt(Hero->GetActorLocation());
		State.Chart = Field->Chart();
		State.bRaid = true;
		State.MapName = Field->Title();
		State.Boss = Field->View();
	}
	else if (const AAshenFloor* Below = Floor())
	{
		State.Prompt = Below->Prompt(Hero->GetActorLocation());
		State.Chart = Below->Chart();
		State.MapName = Below->Title();
		State.MapNote = Below->GateWords();
		State.Boss = Below->BossView();
	}
	if (State.Prompt.IsEmpty() && Crossing < 0.f && !IsValid(Inside) && !Raid())
	{
		if (const AAshenCourt* Yard = Court())
		{
			if (const int32 Place = Yard->PlaceAt(Hero->GetActorLocation()); Place != INDEX_NONE)
			{
				const AAshenCourt::FPlace& At = Yard->Get(Place);
				static const TCHAR* Verbs[] = { TEXT("Mine the "), TEXT("Fell the "), TEXT("Gather the ") };
				State.Prompt = At.Page.IsNone() ? Verbs[FMath::Clamp(At.Kind, 0, 2)] + At.Say.ToLower() : At.Say;
			}
		}
		if (State.Prompt.IsEmpty() && bWaterSeen)
		{
			State.Prompt = bRichSeen ? TEXT("Cast at the stirring water: rare fish feed here") : TEXT("Cast a line");
		}
	}
	if (Angling > 0 || Working_ >= 0)
	{
		State.Prompt.Reset();
	}
	ShownPrompt = State.Prompt;
	if (State.Prompt.IsEmpty() && PushFor >= 2.2f && Working_ < 0 && Angling == 0)
	{
		State.Prompt = TEXT("Caught on something? Step free");
	}
	if (Reading >= 0.f)
	{
		State.Bar = Reading / 2.5f;
		State.BarName = TEXT("Reading the Return Scroll");
	}
	else if (Working_ >= 0)
	{
		static const TCHAR* Doing[] = { TEXT("Mining"), TEXT("Logging"), TEXT("Herbalism"), TEXT("Fishing") };
		const int32 Trade = FMath::Min(Working_, 3);
		State.WorkTrade = Working_ > 3 || (Working_ == 3 && !Angling) ? FString() : FString(Doing[Trade]);
		State.WorkLevel = Game->TradeLevel(Doing[Trade]);
		State.WorkHue = Working_ == 0 ? FColor(0xB4, 0xC4, 0xDC) : Working_ == 1 ? FColor(0xD8, 0x9A, 0x50) : Working_ == 2 ? FColor(0x8A, 0xDC, 0x78) : FColor(0x5A, 0xB8, 0xF0);
		if (Angling > 0)
		{
			static const TCHAR* Heavy[] = { TEXT("Something small"), TEXT("Something lively"), TEXT("Something heavy"), TEXT("Something enormous") };
			State.Angling = Angling;
			State.bRichWater = bRichWater;
			State.Bar = Angling == 3 ? FMath::Clamp(FishGot, 0.f, 1.f) : Angling == 2 ? 1.f - FishFor / 1.05f : 0.f;
			State.BarName = Angling == 1 ? FString(TEXT("The line is out")) : Angling == 2 ? FString(TEXT("A bite! Strike!")) : FString(Heavy[FMath::Clamp(FishRank, 0, 3)]);
			State.BarUnder = Angling == 1 ? TEXT("Strike with F when the float goes under. Walk away to stop.") : Angling == 2 ? TEXT("Press F now") : TEXT("Hold F to reel in, let go to give line. Keep the hook in the light.");
			State.FishZone = FishZone;
			State.FishWide = FishWide;
			State.FishPos = FishPos;
		}
		else
		{
			State.Bar = CourtPlace != INDEX_NONE ? WorkFor / WorkTakes : Floor() ? Floor()->Gathered(Gathering) : 0.f;
			State.BarName = Working_ == 0 ? TEXT("Mining: ") + WorkName : Working_ == 1 ? TEXT("Felling: ") + WorkName : Working_ == 2 ? TEXT("Gathering: ") + WorkName : Working_ == 4 ? FString(TEXT("Opening the chest")) : FString(TEXT("Setting them free"));
			State.BarUnder = Working_ <= 2 ? FString::Printf(TEXT("Rank %d.  Moving stops the work."), WorkRank) : FString();
		}
	}
	State.At = FVector2D(Hero->GetActorLocation());
	if (Town && !IsValid(Inside))
	{
		State.bInTown = true;
		State.Chart = const_cast<AAshenTown*>(Town)->Chart();
		State.MapName = AAshenTown::NameOf(AAshenTown::Standing());
	}
	if (CastPlace != INDEX_NONE && State.Skills.IsValidIndex(CastPlace) && CastWhole > 0.f)
	{
		State.Bar = 1.f - CastFor / CastWhole;
		State.BarName = FString::Printf(TEXT("%s   %.1f"), *State.Skills[CastPlace].Name, CastFor);
		State.WorkTrade.Reset();
		if (const FAshenTreeRow* Own = Game->SkillTree().Find(State.Skills[CastPlace].Id))
		{
			State.BarHue = FAshenLook::Of(*Own->Element).Main;
		}
	}
	State.Facing = Hero->GetActorRotation().Yaw;
	State.Combo = Combo;
	State.Gauge = Gauge;
	State.GaugeName = GaugeName(Game->Hero().Path);
	State.Sheathed = bAway;
	FAshenMeter& Meter = FAshenMeter::Of();
	const double Clock = GetWorld()->GetTimeSeconds();
	Meter.Tick(Clock, DeltaTime);
	if (const APlayerController* Eyes = Cast<APlayerController>(Hero->GetController()); Eyes && AshenUi::Choices().bFloats)
	{
		int32 Wide = 0, High = 0;
		Eyes->GetViewportSize(Wide, High);
		for (const FAshenMeter::FFloat& Each : Meter.Floats)
		{
			FVector2D Spot;
			if (Wide > 0 && High > 0 && Eyes->ProjectWorldLocationToScreen(Each.At, Spot, true))
			{
				State.Numbers.Add({ FVector2f(Spot.X / Wide, Spot.Y / High), Each.Text, Each.Hue, Each.Size, static_cast<float>(Clock - Each.Born), Each.Aside });
			}
		}
	}
	if (const APlayerController* Eyes = Cast<APlayerController>(Hero->GetController()); Eyes && !Opening.IsValid())
	{
		int32 Wide = 0, High = 0;
		Eyes->GetViewportSize(Wide, High);
		// Alone, everything is after the hero, and there is nothing to tell.
		const bool bCompany = UGameplayStatics::GetActorOfClass(this, AAshenPet::StaticClass()) != nullptr || AshenThreat::Company(this) > 1;
		const FVector Eye = Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() : Hero->GetActorLocation();
		for (const ACharacter* Foe : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 2000.f))
		{
			const UAshenMonsterComponent* Look = Foe->FindComponentByClass<UAshenMonsterComponent>();
			const float Far = FVector::Dist(Foe->GetActorLocation(), Hero->GetActorLocation());
			FVector2D Spot;
			if (!Look || Look->bNameless || Look->DisplayName.IsEmpty() || (Foe == LastFoe.Get() && State.Boss.bOn) || Wide < 1 || High < 1
				|| !Eyes->ProjectWorldLocationToScreen(Foe->GetActorLocation() + FVector(0.0, 0.0, Foe->GetSimpleCollisionHalfHeight() + 46.0), Spot, true))
			{
				continue;
			}
			// Not through a wall.
			FHitResult Wall;
			if (Far > 500.f && GetWorld()->LineTraceSingleByObjectType(Wall, Eye, Foe->GetActorLocation() + FVector(0.0, 0.0, 40.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
			{
				continue;
			}
			State.Plates.Add({ FVector2f(Spot.X / Wide, Spot.Y / High), Look->DisplayName, Look->Level > 0 ? AshenRanks::Hue(Look->RankNo) : FLinearColor(0.92f, 0.86f, 0.74f), FMath::Clamp(1.f - (Far - 300.f) / 1700.f, 0.f, 1.f),
				Look->ChantLeft > 0.f ? 1.f - Look->ChantLeft / FMath::Max(Look->ChantWhole, 0.1f) : -1.f, Look->ChantName, Look->RankNo >= 7 && !Look->Mastery ? (Look->Reel > 0.f ? 1.f : Look->Stagger / 100.f) : -1.f });
			// Whom it is after: 1 the hero, 2 the hero by a taunt, 3 somebody else.
			FAshenHudState::FPlate& Plate = State.Plates.Last();
			const AAshenPet* Other = Cast<AAshenPet>(Look->Mark());
			Plate.Mark = Other ? 3 : Look->TauntLeft > 0.f ? 2 : 1;
			Plate.MarkName = Other ? Other->CalledName : FString();
			Plate.Threat = bCompany || Plate.Mark == 2 ? Look->ThreatShare(Hero) : -1.f;
		}
		State.Plates.Sort([](const FAshenHudState::FPlate& A, const FAshenHudState::FPlate& B) { return A.Near > B.Near; });
	}
	auto Lasting = [&State, &Meter](FName Key, const TCHAR* Name, const TCHAR* Sign, float Left, bool bGood)
	{
		// As much as it was ever seen to have is what its bar is measured by.
		float& Whole = Meter.Given.FindOrAdd(Key);
		Whole = FMath::Max(Whole, Left);
		State.Buffs.Add({ Meter.Gave.FindRef(Key), Name, Sign, Left, FMath::Max(Whole, 0.1f), bGood });
	};
	for (auto It = Meter.Given.CreateIterator(); It; ++It)
	{
		const FName Key = It->Key;
		const bool bStill = Buffs.Contains(Key) || (Key == TEXT("guard") && GuardLeft > 0.f) || (Key == TEXT("reg") && RegenLeft > 0.f) || (Key == TEXT("ward") && Shield > 0.f) || (Key == TEXT("slow") && Dragged > 0.f) || Ails.Contains(Key) || (Key == TEXT("full") && Empowered > 0.f);
		if (!bStill)
		{
			It.RemoveCurrent();
		}
	}
	for (const TPair<FName, FVector2f>& Each : Buffs)
	{
		struct FSign { const TCHAR* Key; const TCHAR* Name; const TCHAR* Sign; };
		static const FSign Signs[] = { { TEXT("dmg"), TEXT("Fury"), TEXT("\u2694") }, { TEXT("arm"), TEXT("Stoneskin"), TEXT("\u25C6") }, { TEXT("spd"), TEXT("Haste"), TEXT("\u00BB") }, { TEXT("crt"), TEXT("Keen eye"), TEXT("\u25CE") },
			{ TEXT("lust"), TEXT("Bloodlust"), TEXT("\u2665") }, { TEXT("mpr"), TEXT("Clarity"), TEXT("\u2666") }, { TEXT("cdr"), TEXT("Quickened"), TEXT("\u21BB") }, { TEXT("reg"), TEXT("Renewal"), TEXT("\u271A") } };
		const FSign* Own = Algo::FindByPredicate(Signs, [&Each](const FSign& One) { return Each.Key == One.Key; });
		Lasting(Each.Key, Own ? Own->Name : *Each.Key.ToString(), Own ? Own->Sign : TEXT("\u2605"), Each.Value.Y, true);
	}
	if (GuardLeft > 0.f) Lasting(TEXT("guard"), TEXT("Guard"), TEXT("\u25D6"), GuardLeft, true);
	if (RegenLeft > 0.f) Lasting(TEXT("reg"), TEXT("Renewal"), TEXT("\u271A"), RegenLeft, true);
	if (Shield > 0.f) Lasting(TEXT("ward"), TEXT("Ward"), TEXT("\u25C9"), ShieldTime, true);
	if (Empowered > 0.f) Lasting(TEXT("full"), TEXT("Empowered"), TEXT("\u2605"), Empowered, true);
	if (Game->Hero().Meal > 0) Lasting(TEXT("meal"), TEXT("Well fed"), TEXT("\u2668"), 0.f, true);
	if (Game->Hero().DishFloors > 0) Lasting(TEXT("dish"), TEXT("A good dish"), TEXT("\u2668"), 0.f, true);
	if (Dragged > 0.f) Lasting(TEXT("slow"), TEXT("Slowed"), TEXT("\u25BC"), Dragged, false);
	for (const TPair<FName, FVector2f>& Each : Ails)
	{
		Lasting(Each.Key, Each.Key == TEXT("burn") ? TEXT("Burning") : Each.Key == TEXT("poison") ? TEXT("Poisoned") : TEXT("Acid"), Each.Key == TEXT("burn") ? TEXT("\u2668") : TEXT("\u2620"), Each.Value.Y, false);
	}
	if (const int32 Step = AshenUi::Choices().bHints ? Game->StepNow() : INDEX_NONE; Step != INDEX_NONE)
	{
		const UAshenGame::FLesson& Now = UAshenGame::FirstSteps()[Step];
		State.Quests.Add({ FString::Printf(TEXT("First steps: %s"), Now.Title), FString(Now.Goal).Replace(TEXT("{key}"), *AshenUi::KeyName(AshenUi::KeyFor(Now.Key))), Step, UAshenGame::FirstSteps().Num() });
	}
	for (const FAshenQuest& Quest : Game->Hero().Quests)
	{
		State.Quests.Add({ Quest.Title, Quest.Goal, Game->QuestProgress(Quest), Quest.Need });
	}
	if (!State.Boss.bOn && FoeFor > 0.f && LastFoe.IsValid() && AshenCombat::IsAlive(LastFoe.Get()))
	{
		const UAshenMonsterComponent* Foe = LastFoe->FindComponentByClass<UAshenMonsterComponent>();
		State.Foe = Foe ? Foe->DisplayName : FString();
		if (Foe && Foe->Traits.Num() > 1)
		{
			State.Foe += TEXT("  ") + AshenStyle::Said(Foe->Traits[1]);
		}
		State.FoeColour = Foe && Foe->Level > 0 ? AshenRanks::LevelHue(Foe->Level, HeroLevel()) : FLinearColor(0.92f, 0.86f, 0.74f);
		State.FoeHealth = AshenCombat::GetNumber(LastFoe.Get(), TEXT("Current HP")) / FMath::Max(AshenCombat::GetNumber(LastFoe.Get(), TEXT("Max HP"), 1.0), 1.0);
	}
	Game->Got.RemoveAll([](const UAshenGame::FGot& Each) { return FPlatformTime::Seconds() - Each.When > 6.0; });
	State.Got = Game->Got;
	ToastLeft -= DeltaTime;
	State.Toast = ToastLeft > 0.f ? Toast : FString();
	Hud->Show(State);
}

FRotator UAshenKitComponent::SkillAim() const
{
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	FRotator Aim(0.f, Hero->GetControlRotation().Yaw, 0.f);
	if (AshenUi::Choices().bNearest)
	{
		double Least = MAX_dbl;
		for (const ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 1400.f))
		{
			const FVector To = Enemy->GetActorLocation() - Hero->GetActorLocation();
			if (To.SizeSquared2D() < Least)
			{
				Least = To.SizeSquared2D();
				Aim.Yaw = To.Rotation().Yaw;
			}
		}
	}
	return Aim;
}

void UAshenKitComponent::MarkAim()
{
	const AshenUi::FChoices& Now = AshenUi::Choices();
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	// The foe a skill would find, or the ground ahead of the hero.
	const ACharacter* Foe = nullptr;
	bool bAny = false;
	const FVector Ahead = SkillAim().Vector();
	if (Now.Marker != 5 && !bAway && !Screen.IsValid())
	{
		double Best = 0.82;
		for (const ACharacter* Enemy : AshenCombat::EnemiesNear(Hero, Hero->GetActorLocation(), 1500.f))
		{
			bAny = true;
			const double Straight = FVector::DotProduct(Ahead, (Enemy->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D());
			if (Straight > Best)
			{
				Best = Straight;
				Foe = Enemy;
			}
		}
	}
	if (!IsValid(AimMark))
	{
		UMaterialInterface* Ink = bAny ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AshenDescent/Materials/M_AshenMark.M_AshenMark"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (!Ink)
		{
			return;
		}
		AimMark = NewObject<UStaticMeshComponent>(GetOwner());
		AimMark->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		AimMark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AimMark->SetCanEverAffectNavigation(false);
		AimMark->SetCastShadow(false);
		AimMark->SetUsingAbsoluteLocation(true);
		AimMark->SetUsingAbsoluteRotation(true);
		AimMark->SetUsingAbsoluteScale(true);
		AimMark->SetupAttachment(GetOwner()->GetRootComponent());
		AimMark->RegisterComponent();
		AimMark->SetMaterial(0, UMaterialInstanceDynamic::Create(Ink, AimMark));
	}
	AimMark->SetVisibility(bAny);
	if (!bAny)
	{
		return;
	}
	const ACharacter* On = Foe ? Foe : Hero;
	FVector Middle = On->GetActorLocation() - FVector(0.f, 0.f, On->GetSimpleCollisionHalfHeight() - 5.f) + (Foe ? FVector::ZeroVector : Ahead * 620.0);
	const float R = (Foe ? FMath::Max(On->GetSimpleCollisionRadius() * 1.6f, 60.f) : 60.f) * Now.MarkerSize * (Now.Marker == 4 ? 0.35f : 1.f);
	if (Now.bNearest || Foe || MarkAt.IsZero() || FVector::DistSquared(MarkAt, Middle) > FMath::Square(500.0))
	{
		MarkAt = FMath::VInterpTo(MarkAt.IsZero() ? Middle : MarkAt, Middle, GetWorld()->GetDeltaSeconds(), 16.f);
	}
	else
	{
		MarkAt = Middle;
	}
	AimMark->SetWorldLocation(MarkAt);
	AimMark->SetWorldScale3D(FVector(R * 2.4f / 100.f));
	if (UMaterialInstanceDynamic* Ink = Cast<UMaterialInstanceDynamic>(AimMark->GetMaterial(0)))
	{
		UAshenGame* Game = UAshenGame::Get(this);
		FLinearColor Colour = Now.MarkerColour == 0 ? AshenUi::ClassColour(Game ? Game->Hero().HeroClass : NAME_None) : FLinearColor(FColor::FromHex(AshenUi::MarkerColours[Now.MarkerColour].Code));
		Colour.A = Foe ? 0.9f : 0.4f;
		Ink->SetVectorParameterValue(TEXT("Colour"), Colour);
		Ink->SetScalarParameterValue(TEXT("Shape"), Now.Marker);
	}
}

void UAshenKitComponent::Afflict(FName What, float PerSecond, float Seconds)
{
	FVector2f& Own = Ails.FindOrAdd(What);
	Own = FVector2f(FMath::Max(Own.X, PerSecond), FMath::Max(Own.Y, Seconds));
}

void UAshenKitComponent::Sting(float Amount)
{
	AActor* Hero = GetOwner();
	if (Amount <= 0.f || !AshenCombat::IsAlive(Hero))
	{
		return;
	}
	const double Now = AshenCombat::GetNumber(Hero, TEXT("Current HP")), Least = AshenCombat::GetNumber(Hero, TEXT("Max HP"), 1.0) * 0.02, After = FMath::Max(Now - Amount, FMath::Min(Now, Least));
	AshenCombat::SetNumber(Hero, TEXT("Current HP"), After);
	FAshenMeter::Of().Hurt(Hero->GetActorLocation() + FVector(0.f, 0.f, 60.f), Now - After, GetWorld()->GetTimeSeconds());
	Quiet = 0.f;
}

bool UAshenKitComponent::StepFree()
{
	ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (!Hero || PushFor < 2.2f)
	{
		return false;
	}
	for (int32 Index = Trail.Num() - 1; Index >= 0; --Index)
	{
		if (FVector::Dist2D(Trail[Index], Hero->GetActorLocation()) > 550.0 || Index == 0)
		{
			const FVector To = Trail[Index] + FVector(0.0, 0.0, 8.0);
			Trail.SetNum(Index + 1);
			PushFor = 0.f;
			return Hero->TeleportTo(To, Hero->GetActorRotation());
		}
	}
	return false;
}

void UAshenKitComponent::Tell(const FString& Message, float Seconds) const
{
	Toast = Message;
	ToastLeft = Seconds;
}

void UAshenKitComponent::Zoom(float Step)
{
	if (USpringArmComponent* Arm = GetOwner()->FindComponentByClass<USpringArmComponent>())
	{
		AshenUi::FChoices& Kept = AshenUi::Choices();
		// Scrolling in starts from where a wall has pushed the camera, not from behind it.
		Kept.Camera = FMath::Clamp(Kept.Camera + Step, 220.f, 1100.f);
		Arm->TargetArmLength = FMath::Clamp(Arm->TargetArmLength, 100.f, Raid() ? 1500.f : 1100.f);
		AshenUi::Save();
	}
}

void UAshenKitComponent::EaseCamera(float DeltaTime)
{
	const AshenUi::FChoices& Now = AshenUi::Choices();
	if (UCameraComponent* Eye = GetOwner()->FindComponentByClass<UCameraComponent>())
	{
		Eye->SetFieldOfView(Now.View);
		Eye->PostProcessSettings.bOverride_ColorGamma = true;
		Eye->PostProcessSettings.ColorGamma = FVector4(1.0, 1.0, 1.0, Now.Brightness);
	}
	const ACharacter* Hero = Cast<ACharacter>(GetOwner());
	if (AController* Head = Hero ? Hero->GetController() : nullptr)
	{
		// The mouse's own speed and sense, laid over the template's.
		const FRotator Is = Head->GetControlRotation();
		const FRotator By = (Is - LastLook).GetNormalized();
		if (bCameraSet && (Now.bInvert || !FMath::IsNearlyEqual(Now.Mouse, 1.f)) && FMath::Abs(By.Yaw) < 40.0 && FMath::Abs(By.Pitch) < 40.0)
		{
			const double Pitch = FRotator::NormalizeAxis(LastLook.Pitch) + By.Pitch * Now.Mouse * (Now.bInvert ? -1.0 : 1.0);
			Head->SetControlRotation(FRotator(FMath::Clamp(Pitch, -80.0, 80.0), LastLook.Yaw + By.Yaw * Now.Mouse, 0.0));
		}
		LastLook = Head->GetControlRotation();
	}
	// Falling behind gives up sharpness a little at a time, and earns it back slowly.
	Behind = FMath::FInterpTo(Behind, FMath::Clamp(DeltaTime, 0.f, 0.1f), DeltaTime, 1.5f);
	if (!Now.bSmooth)
	{
		Eased = 1.f;
	}
	else if (Behind > 1.f / 42.f)
	{
		Eased = FMath::Max(Eased - DeltaTime * 0.06f, 0.72f);
	}
	else if (Behind < 1.f / 54.f)
	{
		Eased = FMath::Min(Eased + DeltaTime * 0.03f, 1.f);
	}
	static IConsoleVariable* Dots = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
	const float Want = FMath::RoundToFloat(Now.Sharpness * Eased * 25.f) * 4.f;
	if (Dots && !FMath::IsNearlyEqual(Drawn, Want))
	{
		Drawn = Want;
		Dots->Set(Want, ECVF_SetByGameSetting);
	}
	if (USpringArmComponent* Arm = GetOwner()->FindComponentByClass<USpringArmComponent>())
	{
		// The first frame takes the kept distance at once.
		// Room to see something enormous.
		const float Wanted = AshenUi::Choices().Camera * (Raid() ? 2.3f : 1.f);
		float Free = Wanted;
		if (Hero && Hero->GetController())
		{
			// Whatever stops a body stops the eye as well, painted wall or not: nothing solid may stand between it and the hero.
			const FVector From = Hero->GetActorLocation() + FVector(0.f, 0.f, 45.f), Back = -Hero->GetControlRotation().Vector();
			TArray<FHitResult> Hits;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(AshenEye), false, Hero);
			FCollisionObjectQueryParams Kinds(ECC_WorldStatic);
			Kinds.AddObjectTypesToQuery(ECC_WorldDynamic);
			GetWorld()->SweepMultiByObjectType(Hits, From, From + Back * (Wanted + 30.f), FQuat::Identity, Kinds, FCollisionShape::MakeSphere(16.f), Query);
			for (const FHitResult& Each : Hits)
			{
				const UPrimitiveComponent* What = Each.GetComponent();
				if (What && !Each.bStartPenetrating && What->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block && !Cast<APawn>(Each.GetActor()))
				{
					Free = FMath::Min(Free, FMath::Max(Each.Distance - 12.f, 70.f));
				}
			}
		}
		// In at once, and out again gently.
		const float Is = Arm->TargetArmLength;
		Arm->TargetArmLength = !bCameraSet ? Free : Free < Is - 1.f && Free < Wanted - 1.f ? FMath::FInterpTo(Is, Free, DeltaTime, 30.f) : FMath::FInterpTo(Is, Free, DeltaTime, Free < Wanted - 1.f ? 5.f : 9.f);
		if (Free < Wanted - 1.f && Arm->TargetArmLength > Free + 40.f)
		{
			Arm->TargetArmLength = Free + 40.f;
		}
		// With a wall at the hero's back it looks over the shoulder, not through the head.
		const float Tight = FMath::Clamp((300.f - Free) / 230.f, 0.f, 1.f);
		EyeLift = FMath::FInterpTo(EyeLift, Tight, DeltaTime, 7.f);
		bCameraSet = true;
		Shaking = FMath::Max(Shaking - DeltaTime * 2.6f, 0.f);
		const float Beat = GetWorld()->GetTimeSeconds() * 38.f, Far = Now.bShake ? Shaking * Shaking * 9.f : 0.f;
		Arm->SocketOffset = FVector(0.f, FMath::Sin(Beat) * Far + EyeLift * 24.f, FMath::Sin(Beat * 1.37f + 1.f) * Far + EyeLift * 44.f);
	}
}

void UAshenKitComponent::Say(const FString& Message) const
{
	Toast = Message;
	ToastLeft = 2.f;
}

FString UAshenKitComponent::TradePoke(const FString& What)
{
	return SAshenTrade::Poke(What);
}
