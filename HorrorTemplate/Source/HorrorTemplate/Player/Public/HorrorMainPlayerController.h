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
class UHorrorConversationComponent;
class UHorrorPhoneComponent;
class UHorrorMessagesComponent;
class UHorrorPhoneCameraComponent;
class UHorrorPhoneCallComponent;
class UUserWidget;
class UQuestManagerComponent;
class UForcedLookComponent;
class USceneControlComponent;
class UHorrorHUDWidget;
class UHorrorMenuWidget;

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
 *  Pause menu: Esc (the pawn's Cancel) opens PauseMenuClass - the game pauses, the cursor shows; the menu's
 *  Resume / Escape calls Close Pause Menu. Applies the player's settings (UHorrorSettingsSubsystem) on possess.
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

	/** Conversations (dialogues with choices) of the player */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Conversation", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHorrorConversationComponent> Conversation;

	/** The player's phone (TAB): spawns the phone actor, apps, flashlight mode. Battery saved with the controller */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Phone", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHorrorPhoneComponent> Phone;

	/** The phone's text messages: contacts, chats, conversations (dialogue graphs). Saved with the controller */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Phone", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHorrorMessagesComponent> Messages;

	/** The phone camera (camera view, filter, photos and their save) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Phone", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHorrorPhoneCameraComponent> PhoneCamera;

	/** Incoming phone calls (ringing, the call's dialogue, the call log saved with the controller) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Phone", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHorrorPhoneCallComponent> Calls;

	/** A UI that holds the input (the dialogue): it gets the focus back when the pause menu closes */
	TWeakObjectPtr<UUserWidget> ModalWidget;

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

	/** Pause menu screen (WBP_Pause). Leave empty for no pause menu */
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<UHorrorMenuWidget> PauseMenuClass;

	/** Z order of the pause menu (above the HUD and its fades) */
	UPROPERTY(EditAnywhere, Category="UI")
	int32 PauseMenuZOrder = 50;

	/** The pause menu, created on first use */
	UPROPERTY(Transient)
	TObjectPtr<UHorrorMenuWidget> PauseMenu;

	/** The cursor was visible before pausing (a UI with the cursor was open): it stays after resuming */
	bool bCursorBeforePause = false;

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

	UFUNCTION(BlueprintPure, Category="Conversation")
	UHorrorConversationComponent* GetConversation() const { return Conversation; }

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneComponent* GetPhone() const { return Phone; }

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorMessagesComponent* GetMessages() const { return Messages; }

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneCameraComponent* GetPhoneCamera() const { return PhoneCamera; }

	UFUNCTION(BlueprintPure, Category="Phone")
	UHorrorPhoneCallComponent* GetCalls() const { return Calls; }

	/**
	 *  A widget that holds the input with UI-only mode (the dialogue). Closing the pause menu focuses it again
	 *  instead of going back to the game. Null = none
	 */
	void SetModalWidget(UUserWidget* InWidget);

	// IDialogueStateProvider
	virtual void GetDialogueTags_Implementation(FGameplayTagContainer& OutTags) const override;

	// ISaveKitSaveable
	virtual FSaveKitPolicy GetSavePolicy_Implementation() const override;
	virtual void OnPreSave_Implementation() override;
	virtual void OnSaveDataLoaded_Implementation() override;

	/** Returns the HUD widget, or null if none was spawned */
	UFUNCTION(BlueprintPure, Category="UI")
	UHorrorHUDWidget* GetHUDWidget() const { return HUDWidget; }

	/** Pauses the game and shows the pause menu. Not during game over */
	UFUNCTION(BlueprintCallable, Category="UI")
	void OpenPauseMenu();

	/** Hides the pause menu and resumes the game (the menu's Resume button and Escape) */
	UFUNCTION(BlueprintCallable, Category="UI")
	void ClosePauseMenu();

	UFUNCTION(BlueprintCallable, Category="UI")
	void TogglePauseMenu();

	UFUNCTION(BlueprintPure, Category="UI")
	bool IsPauseMenuOpen() const;

	/** Returns the pause menu widget (null until it was opened once) */
	UFUNCTION(BlueprintPure, Category="UI")
	UHorrorMenuWidget* GetPauseMenu() const { return PauseMenu; }
};
