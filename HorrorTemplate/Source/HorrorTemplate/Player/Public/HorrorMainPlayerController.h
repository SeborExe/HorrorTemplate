// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Dialogue/DialogueStateProvider.h"
#include "HorrorMainPlayerController.generated.h"

class UInputMappingContext;
class UInventoryComponent;
class UQuestManagerComponent;
class UHorrorHUDWidget;

/**
 *  First person Player Controller for the Horror game.
 *  Registers the Enhanced Input mapping contexts for the local player.
 *  Owns the inventory and the quest log (UQuestManagerComponent), which survive pawn death / respawn.
 *  Is the dialogue state provider: dialogue tag conditions see the quest log's granted
 *  tags (story flags) plus the ItemTags of every held item.
 *  Spawns the HUD widget for local players and rebinds it to each possessed pawn.
 *  Blueprint subclasses supply the actual UInputMappingContext assets and HUD class.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AHorrorMainPlayerController : public APlayerController, public IDialogueStateProvider
{
	GENERATED_BODY()

public:

	/** Constructor */
	AHorrorMainPlayerController();

protected:

	/** Input Mapping Contexts added for the local player during input setup */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/** Priority used when registering the mapping contexts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input", meta = (ClampMin = 0))
	int32 InputMappingPriority = 0;

	/** Holds owned items and the items equipped in each hand */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Inventory", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInventoryComponent> Inventory;

	/** Quest progress and granted story tags. Found by UQuestFunctionLibrary::GetQuestManager */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Quest", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UQuestManagerComponent> QuestManager;

	/** HUD widget class to spawn for the local player. Leave empty for no HUD */
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<UHorrorHUDWidget> HUDWidgetClass;

	/** The spawned HUD widget */
	UPROPERTY(Transient)
	TObjectPtr<UHorrorHUDWidget> HUDWidget;

	/** Registers the Enhanced Input mapping contexts */
	virtual void SetupInputComponent() override;

	/** Rebuilds equipped item visuals on the newly possessed pawn */
	virtual void OnPossess(APawn* InPawn) override;

	/** Tears down equipped item visuals from the released pawn */
	virtual void OnUnPossess() override;

public:

	/** Returns the inventory component */
	UFUNCTION(BlueprintPure, Category="Inventory")
	UInventoryComponent* GetInventory() const { return Inventory; }

	/** Returns the quest log */
	UFUNCTION(BlueprintPure, Category="Quest")
	UQuestManagerComponent* GetQuestManager() const { return QuestManager; }

	// IDialogueStateProvider
	virtual void GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const override;

	/** Returns the HUD widget, or null if none was spawned */
	UFUNCTION(BlueprintPure, Category="UI")
	UHorrorHUDWidget* GetHUDWidget() const { return HUDWidget; }
};
