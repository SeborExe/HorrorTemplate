// Copyright Epic Games, Inc. All Rights Reserved.


#include "HorrorMainPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "InventoryComponent.h"
#include "JournalComponent.h"
#include "MonologueComponent.h"
#include "ItemBase.h"
#include "HorrorQuestManagerComponent.h"
#include "ForcedLookComponent.h"
#include "SceneControlComponent.h"
#include "SaveKitSubsystem.h"
#include "HorrorPlayerPawn.h"
#include "HorrorHUDWidget.h"
#include "Blueprint/UserWidget.h"
#include "HorrorTemplate.h"

AHorrorMainPlayerController::AHorrorMainPlayerController()
{
	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));
	QuestManager = CreateDefaultSubobject<UHorrorQuestManagerComponent>(TEXT("QuestManager"));
	ForcedLook = CreateDefaultSubobject<UForcedLookComponent>(TEXT("ForcedLook"));
	SceneControl = CreateDefaultSubobject<USceneControlComponent>(TEXT("SceneControl"));
	Journal = CreateDefaultSubobject<UJournalComponent>(TEXT("Journal"));
	Monologue = CreateDefaultSubobject<UMonologueComponent>(TEXT("Monologue"));
}

void AHorrorMainPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// one session per game; the local player on the server starts it if nothing else did
	if (!bStartSaveSessionIfNone || !HasAuthority() || !IsLocalPlayerController())
	{
		return;
	}

	USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this);
	if (!SaveKit || SaveKit->HasActiveSession())
	{
		return;
	}

	// don't delete what is already in the slot - it is only overwritten by the next save
	SaveKit->StartNewGame(DefaultSaveSlot, DefaultSaveDisplayName, /*bDeleteExistingSlot*/ false);

	// a session started mid-world needs one (empty) restore pass, or SaveKit won't track this world
	// (placed actors destroyed from now on, e.g. picked up items, would not be remembered)
	SaveKit->ApplyToWorld();

	UE_LOG(LogHorrorTemplate, Log, TEXT("Started a save session in slot '%s'."), *DefaultSaveSlot);
}

void AHorrorMainPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// mapping contexts are per local player
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		for (const TObjectPtr<UInputMappingContext>& MappingContext : DefaultMappingContexts)
		{
			if (MappingContext)
			{
				Subsystem->AddMappingContext(MappingContext, InputMappingPriority);
			}
		}
	}
	else
	{
		UE_LOG(LogHorrorTemplate, Error, TEXT("'%s' could not find the EnhancedInputLocalPlayerSubsystem. This project requires Enhanced Input."), *GetNameSafe(this));
	}
}

void AHorrorMainPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// HUD first, so it receives the equip broadcasts from the inventory below
	if (IsLocalPlayerController() && HUDWidgetClass)
	{
		if (!HUDWidget)
		{
			HUDWidget = CreateWidget<UHorrorHUDWidget>(this, HUDWidgetClass);

			if (HUDWidget)
			{
				HUDWidget->AddToPlayerScreen(0);
				HUDWidget->SetupInventory(Inventory);
				HUDWidget->SetupQuests(QuestManager);
				HUDWidget->SetupJournal(Journal);
			}
			else
			{
				UE_LOG(LogHorrorTemplate, Error, TEXT("'%s' could not spawn the HUD widget."), *GetNameSafe(this));
			}
		}

		if (HUDWidget)
		{
			const AHorrorPlayerPawn* HorrorPawn = Cast<AHorrorPlayerPawn>(InPawn);
			HUDWidget->SetupInteraction(HorrorPawn ? HorrorPawn->GetInteraction() : nullptr);
			HUDWidget->SetupHiding(HorrorPawn ? HorrorPawn->GetHiding() : nullptr);
		}
	}

	// GetPawn() is valid past Super::OnPossess, so the inventory can attach to it
	if (Inventory)
	{
		Inventory->HandlePawnChanged(InPawn);
	}
}

void AHorrorMainPlayerController::OnUnPossess()
{
	if (Inventory)
	{
		Inventory->HandlePawnChanged(nullptr);
	}

	// the pawn's interaction component is going away with it
	if (HUDWidget)
	{
		HUDWidget->SetupInteraction(nullptr);
		HUDWidget->SetupHiding(nullptr);
	}

	Super::OnUnPossess();
}

void AHorrorMainPlayerController::GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const
{
	// story flags granted by quests, dialogue actions or scripted events
	if (QuestManager)
	{
		OutTags.AppendTags(QuestManager->GetGrantedTags());
	}

	// held items, so a line can ask "does the player have the basement key?"
	if (Inventory)
	{
		for (const AItemBase* Item : Inventory->GetItems())
		{
			if (Item && Item->GetItemTag().IsValid())
			{
				OutTags.AddTag(Item->GetItemTag());
			}
		}
	}
}

FSaveKitPolicy AHorrorMainPlayerController::GetSavePolicy_Implementation() const
{
	// spawned at runtime and never respawned: needs a fixed id. Global, so it follows the player between maps
	FSaveKitPolicy Policy;
	Policy.Id = TEXT("Player");
	Policy.Scope = ESaveKitScope::Global;
	return Policy;
}

void AHorrorMainPlayerController::OnPreSave_Implementation()
{
	SavedControlRotation = GetControlRotation();
}

void AHorrorMainPlayerController::OnSaveDataLoaded_Implementation()
{
	// after a map change the view starts from the PlayerStart, only a loaded game restores it
	const USaveKitSubsystem* SaveKit = USaveKitSubsystem::Get(this);
	if (SaveKit && SaveKit->IsWorldFromSaveFile())
	{
		SetControlRotation(SavedControlRotation);
	}
}
