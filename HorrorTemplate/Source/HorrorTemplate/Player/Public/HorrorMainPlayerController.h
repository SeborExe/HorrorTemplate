// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Dialogue/DialogueStateProvider.h"
#include "SaveKitSaveable.h"
#include "HorrorMainPlayerController.generated.h"

class UInputMappingContext;
class UInventoryComponent;
class UJournalComponent;
class UMonologueComponent;
class UQuestManagerComponent;
class UForcedLookComponent;
class USceneControlComponent;
class UHorrorHUDWidget;

/**
 *  First person Player Controller for the Horror game.
 *  Registers the Enhanced Input mapping contexts for the local player.
 *  Owns the inventory and the quest log (UHorrorQuestManagerComponent), which survive pawn death / respawn.
 *  Is the dialogue state provider: dialogue tag conditions see the quest log's granted
 *  tags (story flags) plus the ItemTags of every held item.
 *  Spawns the HUD widget for local players and rebinds it to each possessed pawn.
 *  Owns the forced look (UForcedLookComponent) used by scripted events and jumpscares, and the
 *  scene controls (USceneControlComponent: input lock, fades, scene text).
 *  Blueprint subclasses supply the actual UInputMappingContext assets and HUD class.
 *
 *  Saving (SaveKit): saved as the global record "Player", together with its saveable
 *  components (inventory, quest log) and the view rotation. Starts a SaveKit session on
 *  BeginPlay if none is active yet (no main menu yet), so the game can be saved at all.
 */
UCLASS(abstract)
class HORRORTEMPLATE_API AHorrorMainPlayerController : public APlayerController, public IDialogueStateProvider, public ISaveKitSaveable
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

	/** Turns the view to a point and holds it (scripted events, jumpscares). See UHorrorCameraLibrary */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UForcedLookComponent> ForcedLook;

	/** Input lock, fades and scene text for scripted scenes */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Scene", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneControlComponent> SceneControl;

	/** Notes the player has read. Saved with the controller */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Journal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UJournalComponent> Journal;

	/** The player character's monologue / subtitles. Remembers once-lines (saved) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Monologue", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMonologueComponent> Monologue;

	/**
	 *  Start a SaveKit session in DefaultSaveSlot on BeginPlay when none is active, e.g. when the level
	 *  is played directly. A main menu will start the session itself (Start New Game / Load Game)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save")
	bool bStartSaveSessionIfNone = true;

	/** Slot used by the automatically started session. Letters, digits, '_' and '-' only */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save", meta = (EditCondition = "bStartSaveSessionIfNone"))
	FString DefaultSaveSlot = TEXT("Slot_0");

	/** Name shown for the automatically started session's slot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Save", meta = (EditCondition = "bStartSaveSessionIfNone"))
	FString DefaultSaveDisplayName = TEXT("Save");

	/** View rotation at the time of saving. Restored only when the world comes from a save file */
	UPROPERTY(SaveGame)
	FRotator SavedControlRotation = FRotator::ZeroRotator;

	/** HUD widget class to spawn for the local player. Leave empty for no HUD */
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<UHorrorHUDWidget> HUDWidgetClass;

	/** The spawned HUD widget */
	UPROPERTY(Transient)
	TObjectPtr<UHorrorHUDWidget> HUDWidget;

	/** Starts a SaveKit session if needed */
	virtual void BeginPlay() override;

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

	/** Returns the forced look component */
	UFUNCTION(BlueprintPure, Category="Camera")
	UForcedLookComponent* GetForcedLook() const { return ForcedLook; }

	/** Returns the scene control component */
	UFUNCTION(BlueprintPure, Category="Scene")
	USceneControlComponent* GetSceneControlComponent() const { return SceneControl; }

	/** Returns the journal */
	UFUNCTION(BlueprintPure, Category="Journal")
	UJournalComponent* GetJournal() const { return Journal; }

	UFUNCTION(BlueprintPure, Category="Monologue")
	UMonologueComponent* GetMonologue() const { return Monologue; }

	// IDialogueStateProvider
	virtual void GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const override;

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;
	virtual void OnPreSave_Implementation() override;
	virtual void OnSaveDataLoaded_Implementation() override;

	/** Returns the HUD widget, or null if none was spawned */
	UFUNCTION(BlueprintPure, Category="UI")
	UHorrorHUDWidget* GetHUDWidget() const { return HUDWidget; }
};
